#pragma once

#include "cgpui/ui/grid_lanes.hpp"

namespace cgpui {

// Premeasured content independent of lane width (e.g. a fixed-size block).
// Preferred sizes and min/max constraints are in placement.limits.
// min_*_max_content applies an explicit max-content minimum.
struct GridLaneBox {
  GridPlacement placement;
  Size min_content;
  Size max_content;
  // For an auto-sized replaced item set both contributions to its natural
  // outer size and specify the fixed border + padding totals here, even
  // when zero. The intrinsic ratio transfers only the content box.
  std::optional<Size> replaced_edges;
};

struct GridLaneBoxLayout {
  GridLaneLayout lanes;
  // Used physical outer sizes, in source order. Area offsets in lanes
  // are before self alignment; the caller positions within each area.
  std::vector<Size> sizes;
};

// Resolve cyclic percentages for track contributions, then use each
// assigned grid area and the container's stacking-axis content extent as
// the item's two containing-block dimensions (CSS Grid 3 §4.4.1).
// Auto-sized replaced elements and empty preferred-ratio boxes are
// remeasured after placement. For other width-dependent measurements
// supply outer contributions directly to layout_grid_lanes instead.
[[nodiscard]] Result<GridLaneBoxLayout> layout_grid_lane_boxes(
    const GridTemplate& grid, std::span<const GridLaneBox> boxes, GridLaneOptions options);

} // namespace cgpui
