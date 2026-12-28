#include "element_grid_lane_tracks_internal.hpp"

#include <algorithm>

namespace cgpui::grid_detail {

// §3.3.1: reserve explicitly occupied tracks first. Autos consume the
// next N unoccupied tracks even though their actual placement is later.
Plan lane_occupancy(std::span<LaneItem> items, int count, bool reverse) {
  Plan plan{.columns = count};
  for (const auto& item : items) {
    if (item.range.definite())
      plan.before_columns = std::max(plan.before_columns, -item.range.start);
  }
  plan.columns += plan.before_columns;
  int budget = 0;
  for (auto& item : items) {
    auto& range = item.range;
    if (range.definite()) {
      range.start += plan.before_columns;
      plan.columns = std::max(plan.columns, range.end());
    } else {
      range.span = std::min(range.span, track_limit + plan.before_columns);
      plan.columns = std::max(plan.columns, range.span);
      budget = std::min(axis_limit, budget + range.span);
    }
  }
  // Merge overlapping explicit intervals in O(items + tracks), including
  // when thousands of items all cover the same long run of tracks.
  std::vector<int> ends(plan.columns);
  for (const auto& item : items) {
    const auto& r = item.range;
    if (r.definite()) ends[r.start] = std::max(ends[r.start], r.end());
  }
  std::vector<bool> used(plan.columns);
  int end = 0;
  for (int i = 0; i < plan.columns; ++i) {
    end = std::max(end, ends[i]);
    used[i] = i < end;
  }
  for (int i = 0; i < plan.columns; ++i) {
    const int track = reverse ? plan.columns - 1 - i : i;
    if (!used[track] && budget > 0) { used[track] = true; --budget; }
    if (used[track]) plan.items.push_back({nullptr, {track, 1}, {}});
  }
  return plan;
}

} // namespace cgpui::grid_detail
