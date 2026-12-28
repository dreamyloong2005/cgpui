#pragma once

#include "element_grid_lanes_internal.hpp"

namespace cgpui::grid_detail {

// Both the premeasured API and GridElement use the same track expansion,
// line resolution and hypothetical sizing before stacking starts.
struct LaneTracks {
  Spec spec;
  Axis axis;
  int before;
  float size;
  std::vector<LaneItem> items;
};

[[nodiscard]] Plan lane_occupancy(std::span<LaneItem> items, int count, bool reverse);

[[nodiscard]] Result<LaneTracks> measure_lane_tracks(const GridTemplate& grid,
    std::span<const GridLaneItem> source, GridLaneOptions options,
    std::span<const GridLaneSubgrid> children);

[[nodiscard]] std::optional<float> element_lane_tracks(const Layout& layout, const GridTemplate& grid,
    LayoutInput input, Spec& spec, Plan& plan, Axis& axis, GridLaneOptions options,
    std::vector<GridLaneItem>& source, std::vector<LaneItem>& items);

} // namespace cgpui::grid_detail
