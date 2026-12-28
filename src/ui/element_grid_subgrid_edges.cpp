#include "element_grid_subgrid_internal.hpp"
#include "element_grid_internal.hpp"

#include <algorithm>
#include <map>

namespace cgpui::grid_detail {
namespace {

// CSS Grid §9: when a subgrid's edge tracks are empty, the closest
// occupied track contributes one hypothetical item for each span size.
// Account for the edge itself as well as the expanded span. The span
// is needed when a fixed edge track cannot absorb the full inset.
bool hypothetical(std::vector<Contribution>& items, std::size_t first,
                  std::size_t last, int count, bool leading) {
  const auto distance = [&](const Range& r) { return leading ? r.start : count - r.end(); };
  int empty = count;
  for (auto i = first; i < last; ++i) {
    empty = std::min(empty, distance(items[i].range));
    if (empty == 0) return false;
  }
  // An automatic minimum depends on the tracks of the expanded span.
  // Keep it separate from explicit lengths until §12.5 sizes that span.
  std::map<std::pair<int, bool>, Contribution> largest;
  for (auto i = first; i < last; ++i) {
    const auto& c = items[i];
    if (distance(c.range) != empty) continue;
    auto [it, inserted] = largest.try_emplace(std::pair{c.range.span, c.minimum < 0}, c);
    if (!inserted) merge_projected(it->second, c);
  }
  for (auto& [key, c] : largest) {
    c.participant = nullptr;
    if (leading) c.range.start = 0;
    c.range.span = key.first + empty;
    items.push_back(c);
  }
  return true;
}

} // namespace

void project_items(std::vector<Contribution>& items, std::size_t first,
                   const SharedAxis& from, float start, float end, float gutter) {
  const int count = from.range.span;
  // An empty subgrid still contributes its own edges and the difference
  // between its gutters and the parent's (Grid §9). Model a zero-content
  // item in each track: an interior track receives two half-gutters, an
  // edge track one half-gutter and its outside inset, a lone track both
  // insets. Even a zero here can acquire a gutter in an ancestor subgrid.
  // Keep the spans independent for automatic lane placement (Grid 3 §3.4.1).
  if (items.size() == first) {
    for (int i = 0; i < count; ++i) items.push_back({{i, 1}, 0, 0, 0});
  }
  const auto last = items.size();
  const bool empty_start = start > gutter && hypothetical(items, first, last, count, true);
  const bool empty_end = end > gutter && hypothetical(items, first, last, count, false);
  for (auto i = first; i < items.size(); ++i) {
    auto& c = items[i];
    const float leading = c.range.start == 0 ? start : gutter, trailing = c.range.end() == count ? end : gutter;
    const float inset = leading + trailing;
    if (c.participant) {
      c.baseline_distance += c.last_baseline ? trailing : leading;
      c.baseline_extent += inset;
      if (c.baseline_inset) *c.baseline_inset += inset;
      if (from.reverse) c.last_baseline = !c.last_baseline;
    }
    c.subgrid_inset += inset;
    if (c.range.start == 0) c.subgrid_edge += start;
    if (c.range.end() == count) c.subgrid_edge += end;
    c.range.start = from.reverse ? from.range.end() - c.range.end()
                                 : from.range.start + c.range.start;
  }
  // Project bare edges last, so neither becomes the opposite edge's neighbor.
  const auto floor = [&](bool leading, float amount) {
    if (amount <= 0) return;
    const int track = leading != from.reverse ? from.range.start : from.range.end() - 1;
    Contribution edge{{track, 1}, amount, amount, amount};
    edge.outer_floor = amount;
    items.push_back(edge);
  };
  if (empty_start) floor(true, start);
  if (empty_end) floor(false, end);
}

} // namespace cgpui::grid_detail
