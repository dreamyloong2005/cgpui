#pragma once

#include "cgpui/ui/grid_lane_geometry.hpp"
#include "cgpui/ui/layout.hpp"

namespace cgpui::grid_detail {

// The standalone placement API has no enclosing layout transaction.
[[nodiscard]] Result<Rect> place_lane_absolute(const GridTemplate&, const GridLaneLayout&, Element&,
    EdgeSizes, Point offset, std::optional<Point> anchor, const LayoutInput& parent);
} // namespace cgpui::grid_detail
