#include "archive_internal.hpp"
#include "tile_png_internal.hpp"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <stdexcept>
#include <string_view>

namespace cgpui::maps {
namespace fs = std::filesystem;

bool zip::read(std::istream& input, std::span<std::uint8_t> bytes) {
  return bool(input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())));
}

bool zip::supported_extra(Bytes extra) {
  while (!extra.empty()) {
    if (extra.size() < 4) return false;
    const auto type = u16(extra, 0), length = u16(extra, 2);
    // No ZIP64 fields or alternative Unicode path overriding the XYZ name.
    if (type == 0x0001 || type == 0x7075 || length > extra.size() - 4) return false;
    extra = extra.subspan(4 + length);
  }
  return true;
}

namespace {
using zip::Bytes;
using zip::u16;
using zip::u32;

struct Directory {
  std::uint16_t count;
  std::uint32_t length, offset;
};

Directory locate(std::ifstream& input, std::uint64_t size) {
  constexpr std::size_t end_size = 22;
  if (size < end_size || size > 0xffffffffULL) throw std::invalid_argument("invalid ZIP32 length");
  std::vector<std::uint8_t> tail(std::min<std::uint64_t>(size, end_size + 65535));
  input.seekg(static_cast<std::streamoff>(size - tail.size()));
  if (!zip::read(input, tail)) throw std::invalid_argument("cannot read ZIP end");
  for (auto pos = tail.size() - end_size + 1; pos > 0;) {
    const auto end = Bytes(tail).subspan(--pos);
    if (u32(end, 0) != 0x06054b50 || u16(end, 20) != end.size() - end_size) continue;
    const Directory dir{u16(end, 10), u32(end, 12), u32(end, 16)};
    if (std::uint64_t{dir.offset} + dir.length != size - end.size()) continue;
    if (u32(end, 4) || u16(end, 8) != dir.count || !dir.count || dir.count == 65535 ||
        dir.length > 8 * 1024 * 1024 || dir.length < 46U * dir.count)
      throw std::invalid_argument("unsupported ZIP directory");
    return dir;
  }
  throw std::invalid_argument("missing ZIP directory");
}

bool canonical(std::string_view name) {
  TileId id{};
  const auto last = name.data() + name.size();
  auto first = name.data();
  for (auto part : {&id.z, &id.x, &id.y}) {
    const auto [next, error] = std::from_chars(first, last, *part);
    if (error != std::errc{} || next == last) return false;
    first = next + 1;
  }
  return id.valid() && detail::tile_name(id) == name;
}

zip::Tile entry(Bytes& records) {
  constexpr std::size_t header = 46;
  const auto b = records;
  if (b.size() < header || u32(b, 0) != 0x02014b50)
    throw std::invalid_argument("invalid ZIP central record");
  const auto version = u16(b, 6), flags = u16(b, 8);
  const auto size = u32(b, 24), offset = u32(b, 42);
  const auto name = u16(b, 28), extra = u16(b, 30);
  const auto length = header + name + extra + u16(b, 32);
  const auto mode = u16(b, 40) & 0170000;
  if (version > 20 || (flags & ~0x0800U) || u16(b, 10) || u16(b, 34) ||
      (u16(b, 38) & 0x10) || (b[5] == 3 && mode && mode != 0100000) ||
      !size || size > detail::max_tile_bytes || size != u32(b, 20) ||
      length > b.size() || name > 22 || !zip::supported_extra(b.subspan(header + name, extra)))
    throw std::invalid_argument("unsupported ZIP tile record");
  const std::string_view path(reinterpret_cast<const char*>(b.data() + header), name);
  if (!canonical(path)) throw std::invalid_argument("noncanonical ZIP tile path");
  records = records.subspan(length);
  return {std::string(path), offset, size, u32(b, 16), version, flags};
}

void validate(std::vector<zip::Tile>& tiles, std::uint32_t directory) {
  // Derive exact local-extra lengths from physical order. A local record
  // cannot overlap another or borrow bytes from the central directory.
  std::ranges::sort(tiles, {}, &zip::Tile::offset);
  if (tiles.front().offset) throw std::invalid_argument("unexpected ZIP prefix");
  for (std::size_t i = 0; i < tiles.size(); ++i) {
    auto& tile = tiles[i];
    const auto end = i + 1 < tiles.size() ? tiles[i + 1].offset : directory;
    const auto minimum = std::uint64_t{tile.offset} + zip::local_header_size + tile.name.size() + tile.size;
    if (minimum > end || end - minimum > 65535) throw std::invalid_argument("invalid ZIP tile extent");
    tile.local_extra = static_cast<std::uint16_t>(end - minimum);
  }
  std::ranges::sort(tiles, {}, &zip::Tile::name);
  if (std::ranges::adjacent_find(tiles, {}, &zip::Tile::name) != tiles.end())
    throw std::invalid_argument("duplicate ZIP tile");
}
} // namespace

ArchiveSource::Index::Index(const fs::path& path) {
  std::error_code ec;
  file = fs::absolute(path, ec);
  if (ec || !fs::is_regular_file(file, ec)) throw std::invalid_argument("missing ZIP tile archive");
  size = fs::file_size(file, ec);
  if (ec) throw std::invalid_argument("cannot stat ZIP tile archive");
  std::ifstream input(file, std::ios::binary);
  const auto dir = locate(input, size);
  std::vector<std::uint8_t> bytes(dir.length);
  input.seekg(dir.offset);
  if (!zip::read(input, bytes)) throw std::invalid_argument("cannot read ZIP directory");
  Bytes records(bytes);
  tiles.reserve(dir.count);
  for (unsigned i = 0; i < dir.count; ++i) tiles.push_back(entry(records));
  if (!records.empty()) throw std::invalid_argument("unexpected ZIP directory data");
  validate(tiles, dir.offset);
}

} // namespace cgpui::maps
