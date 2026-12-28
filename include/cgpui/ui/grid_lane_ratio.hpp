#pragma once

#include "cgpui/ui/grid_lanes.hpp"

namespace cgpui {

// Non-replaced, shrink-wrapped Grid Lanes container with a preferred
// physical content-box ratio. Supply independent outer item measures.
// The grid-axis size and limits are in options; an absent stacking_extent
// means auto. Resolve external percentages against the parent first.
// For row lanes with a definite stacking size, omit options.minimum to
// request the automatic block content floor; pass zero to suppress it.
[[nodiscard]] Result<GridLaneLayout> layout_grid_lane_ratio(
    const GridTemplate& grid, std::span<const GridLaneItem> items, GridLaneOptions options,
    GridAspectRatio ratio, float stacking_minimum = 0,
    std::optional<float> stacking_maximum = {});

} // namespace cgpui
