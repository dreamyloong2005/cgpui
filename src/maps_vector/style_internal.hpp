#pragma once

#include "tile_internal.hpp"
#include "cgpui/maps/vector.hpp"

namespace cgpui::maps::mvt {

struct Draw {
  const VectorRule& rule;
  const Item& item;
};

[[nodiscard]] bool valid_style(const VectorStyle& style);
[[nodiscard]] std::expected<DecodedImageBitmap, std::string>
paint(std::span<const Draw> draws, Color background, std::stop_token stop);

} // namespace cgpui::maps::mvt
