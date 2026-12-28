#include "element_grid_lane_baselines_internal.hpp"
#include "element_grid_subgrid_internal.hpp"

#include <algorithm>
#include <cmath>
#include <map>

namespace cgpui::grid_detail {

bool valid_lane_item(const GridLaneItem& item) {
  const auto positive = [](float x) { return std::isfinite(x) && x >= 0; };
  const auto& b = item.baseline;
  return positive(item.min_content) && std::isfinite(item.max_content) && item.max_content >= item.min_content &&
         std::isfinite(item.minimum) && std::isfinite(item.stacking_size) && positive(item.outer_floor) &&
         positive(item.stacking_maximum.value_or(0)) &&
         (!b || (std::isfinite(b->distance) && positive(b->outer_floor)));
}

// §3.4: auto items contribute to every possible start, not just the
// lane that will be chosen later. Group them by span before expansion.
bool size_lanes(Axis& axis, std::span<const LaneItem> items, LaneParent parent, bool hypothetical) {
  if (!axis.needs_measurement()) return true;
  // Keep automatic minima separate: their contribution depends on the
  // tracks at each possible placement, and cannot be maxed with a length
  // until the §6.6 automatic minimum has actually been resolved.
  std::map<std::pair<int, bool>, Contribution> groups;
  LaneBaselines baselines;
  std::vector<Contribution> measures;
  const int count = static_cast<int>(axis.sizes.size());
  std::vector<int> collapsed(count + 1);
  for (int i = 0; i < count; ++i)
    collapsed[i + 1] = collapsed[i] + int(axis.sizing[i].collapsed);
  std::size_t visits = 0;
  ProjectionBudget budget;
  for (const auto& [item, range, index, child] : items) {
    // §3.4.1: auto subgrid descendants contribute at all possible starts.
    std::vector<Contribution> projected;
    if (child && range.span <= count && lane_descendants(budget, *child, axis, parent, range, projected)) {
      if (budget.exceeded) return false;
      if (!range.definite()) group_automatic_lanes(projected);
      for (auto part : projected) {
        const int span = part.range.span;
        const int first = range.definite() ? part.range.start : 0;
        const int last = range.definite() ? first : count - span;
        for (int start = first; start <= last; ++start) {
          if (!range.definite() && collapsed[start + span] != collapsed[start]) continue;
          visits += span;
          if (visits > 16 * 1024 * 1024 || measures.size() >= 1024 * 1024) return false;
          part.range.start = start;
          measures.push_back(part);
        }
      }
      continue;
    }
    if (baselines.add(*item, hypothetical ? Range{unplaced, range.span} : range, parent)) continue;
    if (!hypothetical && range.definite()) {
      measures.push_back({range, item->min_content, item->max_content, item->minimum});
      measures.back().outer_floor = item->outer_floor;
      continue;
    }
    auto& group = groups[{range.span, item->minimum < 0}];
    group.min_content = std::max(group.min_content, item->min_content);
    group.max_content = std::max(group.max_content, item->max_content);
    group.minimum = std::max(group.minimum, item->minimum);
    group.outer_floor = std::max(group.outer_floor, item->outer_floor);
  }
  // Bound virtual expansion and the total track visits separately. Never
  // silently truncate the candidate list when the work budget is exceeded.
  for (auto& [key, group] : groups) {
    const auto span = key.first;
    for (int start = 0; start + span <= count; ++start) {
      if (collapsed[start + span] != collapsed[start]) continue;
      visits += span;
      if (visits > 16 * 1024 * 1024 || measures.size() >= 1024 * 1024) return false;
      group.range = {start, span};
      measures.push_back(group);
    }
  }
  if (!baselines.project(measures, collapsed, visits)) return false;
  axis.measure(std::move(measures));
  return true;
}

std::optional<std::vector<float>> hypothetical_sizes(
    LaneParent parent, std::span<const GridTrack> list, std::span<const GridRepeat> groups,
    std::span<const LaneItem> items) {
  // §3.1.1: before deciding how many copies fit, measure enough copies
  // to include the largest spanner at every distinct phase of a repeat.
  using Mode = GridTrack::Repeat;
  if (std::ranges::all_of(list, [](auto& t) { return t.repeat_mode == Mode::fixed; }) &&
      std::ranges::all_of(groups, [](auto& g) { return g.mode == Mode::fixed; }))
    return std::vector<float>{};
  int largest = 1;
  const auto& spec = parent.columns ? parent.spec.columns : parent.spec.rows;
  for (const auto& item : items) largest = std::max(largest, item.range.span);
  AxisSpec probe;
  probe.available = spec.available;
  probe.gap = spec.gap;
  probe.automatic_minimum = true;
  // Spanners can cross either boundary between the repeat and a fixed
  // neighbor. Keep the neighbors in the probe, but only the repeated
  // entries participate in the per-phase maximum below.
  int begin = 0, end = 0, n = 0;
  const auto append = [&](std::span<const GridTrack> pattern, Mode mode, int copies) {
    if (pattern.empty()) return false;
    if (mode != Mode::fixed) {
      if (n) return false;
      n = static_cast<int>(std::min<std::size_t>(track_limit, pattern.size()));
      copies = (largest + 2 * n - 2) / n;
      begin = probe.count();
    }
    for (int i = 0; i < std::max(copies, 1) && probe.count() < track_limit; ++i) {
      const auto part = pattern.first(std::min<std::size_t>(track_limit - probe.count(), pattern.size()));
      probe.tracks.insert(probe.tracks.end(), part.begin(), part.end());
    }
    if (mode != Mode::fixed) end = probe.count();
    return true;
  };
  for (std::size_t i = 0; i <= list.size(); ++i) {
    for (const auto& g : groups)
      if (static_cast<std::size_t>(g.before) == i && !append(g.tracks, g.mode, g.count)) return {};
    if (i < list.size() && !append(list.subspan(i, 1), list[i].repeat_mode, list[i].repetitions))
      return {};
  }
  if (!n) return {};
  probe.auto_fit.resize(probe.count());
  Axis axis(probe, Plan{.columns = probe.count()}, true);
  if (!size_lanes(axis, items, parent, true)) return {};
  std::vector<float> sizes(n);
  for (int i = begin; i < end; ++i) {
    using K = GridTrack::Kind;
    const auto& t = axis.sizing[i];
    // At the end of intrinsic sizing the growth limit holds the resolved
    // intrinsic maximum, before distribution of leftover space. Counting
    // repeats with only the auto minimum would wrap breakable text even
    // when the repeated pattern should use its max-content contribution.
    if (t.minimum != K::pixels && t.maximum != K::pixels)
      sizes[(i - begin) % n] = std::max(sizes[(i - begin) % n], t.limit);
  }
  return sizes;
}

} // namespace cgpui::grid_detail
