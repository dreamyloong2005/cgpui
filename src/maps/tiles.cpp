#include "cgpui/maps/tiles.hpp"

#include "tile_png_internal.hpp"

#include <cstdint>
#include <fstream>
#include <stdexcept>
#include <utility>
#include <vector>

namespace cgpui::maps {
namespace fs = std::filesystem;

TilePolicy TileSource::policy() const { return {}; }

DirectorySource::DirectorySource(fs::path root, std::string attribution)
    : credit_(std::move(attribution)) {
  if (root.empty() || credit_.empty()) throw std::invalid_argument("Missing tile root or attribution");
  root_ = fs::absolute(root);
}

std::string DirectorySource::attribution() const { return credit_; }

std::expected<DecodedImageBitmap, std::string>
DirectorySource::load(TileId id, std::stop_token stop) const {
  if (stop.stop_requested()) return std::unexpected("cancelled");
  if (!id.valid()) return std::unexpected("invalid XYZ address");

  const auto file = root_ / detail::tile_name(id);
  std::error_code ec;
  if (!fs::is_regular_file(file, ec)) return std::unexpected("missing tile");
  const auto size = fs::file_size(file, ec);
  if (ec) return std::unexpected("cannot stat tile");
  if (size > detail::max_tile_bytes) return std::unexpected("tile exceeds 1 MiB");
  if (size < detail::png_header_size) return std::unexpected("truncated tile");
  if (stop.stop_requested()) return std::unexpected("cancelled");
  std::ifstream input(file, std::ios::binary);
  std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
  if (!input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size)) ||
      input.peek() != std::char_traits<char>::eof()) return std::unexpected("cannot read tile");
  return detail::decode_tile_png(bytes, stop);
}

} // namespace cgpui::maps
