#pragma once

#include "cgpui/ui/grid_lanes.hpp"
#include "cgpui/ui/style_values.hpp"

namespace cgpui {

struct GridLaneScrollport {
  GridLaneLayout lanes;
  Size client; // physical viewport, including padding, excluding scrollbars
  Size scroll; // physical scrollable extent, including padding
  std::vector<Rect> boxes; // source-order margin boxes relative to the content origin
};

// overflow:auto on both axes for independent lanes with a definite physical
// content size (before scrollbars, excluding padding). gutters.width reserves
// space for a vertical bar, gutters.height for a horizontal bar; zero means
// overlay. Direction follows GridLaneStyle, defaulting to columns without it.
//
// Supply fixed nonnegative outer sizes, with auto margins counted as zero.
// Their stacking dimension must equal stacking_size; stacking_maximum,
// remeasurement for wrapping/stretch, out-of-flow and propagated descendant
// overflow are not supported. Relative insets resolve on each layout pass.
[[nodiscard]] Result<GridLaneScrollport> layout_grid_lane_scrollport(
    const GridTemplate& grid, std::span<const GridLaneItem> items, std::span<const Size> outer,
    Size content, EdgeSizes padding, Size gutters);

} // namespace cgpui
