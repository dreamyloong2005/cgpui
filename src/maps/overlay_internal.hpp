#pragma once

#include "cgpui/maps/overlay.hpp"

namespace cgpui::maps::detail {

inline constexpr float marker_radius = 7;
inline constexpr float line_width = 3;

bool intersects_view(std::span<const Point> path, Shape shape, Rect view);

} // namespace cgpui::maps::detail
