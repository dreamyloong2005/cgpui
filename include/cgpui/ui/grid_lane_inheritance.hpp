#pragma once

#include "cgpui/ui/grid_lane_subgrid.hpp"
#include "cgpui/ui/style_values.hpp"

#include <cstddef>

namespace cgpui {

// Pack a Grid Lanes child after an ordinary Grid has assigned its shared
// axis. Pass the child's entry in GridLayout::subgrids, not the parent.
[[nodiscard]] Result<GridLaneLayout> layout_subgridded_grid_lanes(
    const GridTemplate& grid, const GridLayout& assigned, std::span<const GridLaneItem> items,
    GridLaneOptions options = {});

// Nested Grid Lanes on an already sized parent grid axis. The host
// contributes its measurements when sizing the parent and provides
// physical border, padding and reserved scrollbar space here. The used
// grid-axis extent comes from the assigned tracks, not options.available.
// Repeat this call when the reserved space changes.
[[nodiscard]] Result<GridLaneLayout> layout_inherited_grid_lanes(
    const GridTemplate& parent_grid, const GridLaneLayout& parent, std::size_t item_index,
    const GridTemplate& grid, std::span<const GridLaneItem> items, EdgeSizes insets,
    GridLaneOptions options = {});

// Lay out an ordinary Grid sharing the assigned lane of an already
// measured snapshot (including inherited lanes). Its standalone axis
// can then contribute a new stacking size for the host's next pass.
// For intrinsic parent track contributions use layout_grid_lane_subgrids.
[[nodiscard]] Result<GridLayout> layout_grid_lane_subgrid_child(
    const GridTemplate& parent_grid, const GridLaneLayout& parent, GridLaneSubgrid child);

} // namespace cgpui
