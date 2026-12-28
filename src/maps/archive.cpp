#include "archive_internal.hpp"
#include "tile_png_internal.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <stdexcept>
#include <utility>

namespace cgpui::maps {
namespace {

// ZIP's reflected CRC-32. Keep the table immutable across worker threads.
constexpr auto crc_table = [] {
  std::array<std::uint32_t, 256> table{};
  for (std::uint32_t i = 0; i < table.size(); ++i) {
    auto value = i;
    for (int bit = 0; bit < 8; ++bit)
      value = (value >> 1) ^ ((value & 1) ? 0xedb88320U : 0U);
    table[i] = value;
  }
  return table;
}();

bool local_header(std::ifstream& input, const zip::Tile& tile) {
  using zip::u16;
  using zip::u32;
  input.seekg(tile.offset);
  std::array<std::uint8_t, zip::local_header_size> b;
  if (!zip::read(input, b) || u32(b, 0) != 0x04034b50 ||
      u16(b, 4) != tile.version || u16(b, 6) != tile.flags || u16(b, 8) ||
      u32(b, 14) != tile.crc || u32(b, 18) != tile.size || u32(b, 22) != tile.size ||
      u16(b, 26) != tile.name.size() || u16(b, 28) != tile.local_extra)
    return false;
  std::vector<std::uint8_t> fields(tile.name.size() + tile.local_extra);
  return zip::read(input, fields) &&
         std::ranges::equal(zip::Bytes(fields).first(tile.name.size()), tile.name) &&
         zip::supported_extra(zip::Bytes(fields).subspan(tile.name.size()));
}

} // namespace

ArchiveSource::ArchiveSource(std::filesystem::path file, std::string attribution)
    : credit_(std::move(attribution)) {
  if (file.empty() || credit_.empty()) throw std::invalid_argument("Missing tile archive or attribution");
  index_ = std::make_shared<const Index>(file);
}

std::string ArchiveSource::attribution() const { return credit_; }

std::expected<DecodedImageBitmap, std::string>
ArchiveSource::load(TileId id, std::stop_token stop) const {
  if (stop.stop_requested()) return std::unexpected("cancelled");
  if (!id.valid()) return std::unexpected("invalid XYZ address");
  const auto key = detail::tile_name(id);
  const auto it = std::ranges::lower_bound(index_->tiles, key, {}, &zip::Tile::name);
  if (it == index_->tiles.end() || it->name != key) return std::unexpected("missing tile");

  // Separate handles keep parallel loads independent, including their seeks.
  std::ifstream input(index_->file, std::ios::binary | std::ios::ate);
  if (!input || static_cast<std::streamoff>(input.tellg()) != static_cast<std::streamoff>(index_->size))
    return std::unexpected("missing or changed ZIP tile archive");
  if (!local_header(input, *it)) return std::unexpected("invalid ZIP tile header");
  std::vector<std::uint8_t> bytes(it->size);
  std::uint32_t crc = 0xffffffffU;
  std::span<std::uint8_t> remaining(bytes);
  while (!remaining.empty()) {
    if (stop.stop_requested()) return std::unexpected("cancelled");
    const auto chunk = remaining.first(std::min<std::size_t>(remaining.size(), 32768));
    if (!zip::read(input, chunk)) return std::unexpected("cannot read ZIP tile");
    for (auto byte : chunk) crc = (crc >> 8) ^ crc_table[(crc ^ byte) & 0xff];
    remaining = remaining.subspan(chunk.size());
  }
  if (~crc != it->crc) return std::unexpected("ZIP tile CRC mismatch");
  return detail::decode_tile_png(bytes, stop);
}

} // namespace cgpui::maps
