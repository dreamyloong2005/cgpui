#include "element_grid_subgrid_internal.hpp"

#include "element_grid_internal.hpp"

#include <algorithm>
#include <map>
#include <tuple>

namespace cgpui::grid_detail {

// CSS Grid 3 §3.4.2. Re-grouping before projecting an automatic subgrid
// avoids duplicating every candidate track at each level of nesting.
// Leave baseline participants distinct until their shims are known.
void group_automatic_lanes(std::vector<Contribution>& items) {
  std::map<std::tuple<int, bool, int, int>, std::size_t> groups;
  std::size_t used = 0;
  for (const auto& c : items) {
    if (c.participant) {
      items[used++] = c;
      continue;
    }
    auto [it, inserted] = groups.try_emplace({c.range.span, c.minimum < 0, c.candidate_span,
                                              c.candidate_span ? c.range.start : 0}, used);
    if (inserted) {
      items[used++] = c;
      continue;
    }
    merge_projected(items[it->second], c);
  }
  items.resize(used);
}

// §3.4.1: a grid-lanes subgrid's automatic children contribute in every
// possible slot, even in an explicitly placed subgrid. Account for each
// hypothetical outside edge here. project_items subsequently adds the
// actual edge inset or half-gutter, including baseline direction changes.
void project_automatic_lanes(ProjectionBudget* budget, std::vector<Contribution>& source,
                             std::vector<Contribution>& out,
                             int count, float start, float end, float gutter) {
  group_automatic_lanes(source);
  // Check before allocating, not just after projection into the final
  // axis. One automatic subgrid can otherwise materialize millions of
  // descendants that will immediately be regrouped by the outer pass.
  if (budget) {
    for (const auto& item : source) {
      const auto copies = static_cast<std::size_t>(count - std::max(item.range.span, item.candidate_span) + 1);
      budget->candidates += copies;
      budget->visits += copies * item.range.span;
      if (budget->candidates > 1024 * 1024 || budget->visits > 16 * 1024 * 1024) {
        budget->exceeded = true;
        return;
      }
    }
  }
  for (const auto& item : source) {
    const int first = item.candidate_span ? item.range.start : 0;
    const int last = first + count - std::max(item.range.span, item.candidate_span);
    for (int i = first; i <= last; ++i) {
      auto& c = out.emplace_back(item);
      c.candidate_span = 0;
      c.range.start = i;
      const float leading = first == 0 && i != 0 ? positive(start - gutter) : 0;
      const float trailing = last + item.range.span == count && i != last ? positive(end - gutter) : 0;
      if (c.participant) c.baseline_distance += c.last_baseline ? trailing : leading;
      // The virtual edge moves the automatic minimum's transfer cap
      // as well as the content and the floor, just like a real edge.
      c.subgrid_inset += leading + trailing;
    }
  }
}

} // namespace cgpui::grid_detail
