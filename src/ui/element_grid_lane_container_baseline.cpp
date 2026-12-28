#include "cgpui/ui/grid_lane_container_baseline.hpp"

#include <cmath>

namespace cgpui {

Result<GridLaneStackingBaselines> grid_lane_stacking_baselines(
    const GridLaneLayout& layout, std::span<const GridLaneStackingBaselines> subjects,
    std::span<const float> synthesized) {
  const auto invalid = [] {
    return std::unexpected(Error{ErrorCode::invalid_argument, "invalid lane baseline measurement"});
  };
  if (subjects.size() != layout.areas.size() || synthesized.size() != subjects.size()) return invalid();
  GridLaneStackingBaselines result;
  for (bool last : {false, true}) {
    auto& chosen = last ? result.last : result.first;
    std::optional<float> fallback;
    for (std::size_t i = 0; i < subjects.size(); ++i) {
      const auto& area = layout.areas[i];
      const auto local = last ? subjects[i].last : subjects[i].first;
      if (!std::isfinite(synthesized[i]) || !std::isfinite(local.value_or(0))) return invalid();
      if (!(last != layout.fill_reverse ? area.last_in_track : area.first_in_track)) continue;
      // Only edge occupants are eligible. A natural baseline wins over
      // synthesis, even when a different track has a more extreme edge.
      const float at = area.stacking_offset + local.value_or(synthesized[i]);
      if (!std::isfinite(at)) return invalid();
      auto& edge = local ? chosen : fallback;
      if (!edge || (last ? at > *edge : at < *edge)) edge = at;
    }
    if (!chosen) chosen = fallback;
    if (!subjects.empty() && !chosen) return invalid();
  }
  return result;
}

} // namespace cgpui
