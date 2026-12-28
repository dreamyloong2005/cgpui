#pragma once

#include "cgpui/ui/grid_lanes.hpp"

#include <cstddef>

namespace cgpui {

class GridElement;

struct GridLaneSubgrid {
  std::size_t item_index;
  const GridElement& element;
  LayoutInput input{};
};

struct GridLaneSubgridLayout {
  GridLaneLayout lanes;
  std::vector<GridLayout> children; // request order, in local coordinates
};

// Lay out child grids against the actual tracks of the assigned lane.
// On a shared grid axis, descendants replace the host's contributions.
// The host still supplies stacking sizes. The stacking axis is not shared.
[[nodiscard]] Result<GridLaneSubgridLayout> layout_grid_lane_subgrids(
    const GridTemplate& grid, std::span<const GridLaneItem> items, GridLaneOptions options,
    std::span<const GridLaneSubgrid> children);

} // namespace cgpui
