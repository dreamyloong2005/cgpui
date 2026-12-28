#pragma once

#include "cgpui/ui/grid_lanes.hpp"

namespace cgpui {

// CSS Sizing 4 §5.2, resolved physical content sizes. An absent explicit
// size means "none". For controls the host supplies the intrinsic content
// size of the empty widget (not the size of its actual children).
struct GridLaneContainment {
  std::optional<float> width, height;
  Size empty_control;
};

// Size as if empty, override intrinsic dimensions, then lay out the real
// items in that space. As in layout_grid_lanes, options.intrinsic selects
// an indefinite grid axis and an absent stacking_extent an auto stack.
// With an explicit inline-size containment in grid, the block axis still
// measures the real items and ignores any block-axis intrinsic override.
[[nodiscard]] Result<GridLaneLayout> layout_size_contained_grid_lanes(
    const GridTemplate& grid, std::span<const GridLaneItem> items,
    GridLaneOptions options, GridLaneContainment containment);

} // namespace cgpui
