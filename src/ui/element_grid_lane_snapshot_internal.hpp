#pragma once

#include "element_grid_lanes_internal.hpp"

namespace cgpui::grid_detail {

[[nodiscard]] Result<GridLaneLayout> pack_shared_axis(
    LaneParent parent, std::span<const GridLaneItem> items, GridLaneOptions options);

[[nodiscard]] Result<GridLaneLayout> finish_lanes(LaneParent parent, Axis& tracks, float size,
    std::span<const GridLaneItem> source, std::span<const LaneItem> items, GridLaneOptions options,
    std::span<const GridLaneSubgrid> children, std::vector<GridLayout>& layouts);

} // namespace cgpui::grid_detail
