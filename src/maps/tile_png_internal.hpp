#pragma once

#include "cgpui/maps/tiles.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace cgpui::maps::detail {

inline constexpr std::size_t max_tile_bytes = 1024 * 1024;
inline constexpr std::size_t png_header_size = 24;

[[nodiscard]] std::string tile_name(TileId id);
[[nodiscard]] std::expected<DecodedImageBitmap, std::string>
decode_tile_png(std::span<const std::uint8_t> bytes, std::stop_token stop);

} // namespace cgpui::maps::detail
