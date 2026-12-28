#include "tile_png_internal.hpp"

#include "cgpui/renderer/image_decode.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace cgpui::maps::detail {

std::string tile_name(TileId id) {
  return std::to_string(id.z) + "/" + std::to_string(id.x) + "/" + std::to_string(id.y) + ".png";
}

std::expected<DecodedImageBitmap, std::string>
decode_tile_png(std::span<const std::uint8_t> bytes, std::stop_token stop) {
  // Signature, IHDR chunk length/type and big-endian width and height.
  constexpr std::array<std::uint8_t, png_header_size> png_tile{
      137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 'I', 'H', 'D', 'R',
      0, 0, 1, 0, 0, 0, 1, 0};
  if (stop.stop_requested()) return std::unexpected("cancelled");
  if (bytes.size() > max_tile_bytes) return std::unexpected("tile exceeds 1 MiB");
  if (bytes.size() < png_tile.size()) return std::unexpected("truncated tile");
  if (!std::ranges::equal(png_tile, bytes.first(png_tile.size())))
    return std::unexpected("expected 256 x 256 PNG");

  auto decoded = decode_image(bytes, {.max_width = 256, .max_height = 256,
      .max_pixels = 256 * 256, .max_decoded_bytes = 256 * 256 * 4});
  if (stop.stop_requested()) return std::unexpected("cancelled");
  auto& bitmap = decoded.bitmap;
  if (!decoded.ready() || decoded.source_format != EncodedImageFormat::png ||
      bitmap.width != 256 || bitmap.height != 256 || bitmap.stride != 1024 ||
      bitmap.format != ImageFormat::rgba8_unorm || bitmap.pixels.size() != 256 * 256 * 4)
    return std::unexpected("invalid PNG tile");
  return std::move(bitmap);
}

} // namespace cgpui::maps::detail
