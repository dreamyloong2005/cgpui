#pragma once

#include "cgpui/ui/grid_lane_item.hpp"

namespace cgpui::grid_detail {

struct LaneRatioTransfer {
  std::size_t index;
  GridAspectRatio ratio;
  Size edges;
};

[[nodiscard]] bool measure_lane_ratio(const GridLaneBox& box, GridLaneItem& item, bool width,
                                       GridAspectRatio& ratio);
[[nodiscard]] Result<GridLaneLayout> resolve_lane_transfers(
    const GridTemplate& grid, std::span<GridLaneItem> items, GridLaneOptions options, bool width,
    std::span<const LaneRatioTransfer> transfers);

} // namespace cgpui::grid_detail
