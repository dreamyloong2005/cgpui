#pragma once

#include "cgpui/ui/grid_lanes.hpp"

namespace cgpui {

// Both coordinates are measured from logical stacking-start. The caller
// supplies the fallback synthesized from the subject's border box when
// it has no natural baseline. Empty containers export no baseline set.
struct GridLaneStackingBaselines {
  std::optional<float> first, last;
};

// CSS Grid 3 §6.5: measured in-flow subjects in input order. Coordinates
// are local to the item's margin box; the result is content-box relative.
[[nodiscard]] Result<GridLaneStackingBaselines> grid_lane_stacking_baselines(
    const GridLaneLayout& layout, std::span<const GridLaneStackingBaselines> subjects,
    std::span<const float> synthesized);

} // namespace cgpui
