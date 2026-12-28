#include "element_flex_break_rows_internal.hpp"

#include "element_flex_break_inside_internal.hpp"

#include <algorithm>

namespace cgpui::flex_detail {

void project_rows(std::vector<FlexRowBreaks>& rows, const BreakBands& groups, const FragmentSlots& slots,
                  float total, float border_size, bool reverse, FlexBreak inside, std::span<const Band> bands,
                  std::size_t first) {
  // §10: consecutive lines share their boundary; within a line each
  // item has its own flow. Identity and grouping come from placement,
  // not the possibly offset or baseline-aligned child border rectangles.
  for (std::size_t i = 0; i < bands.size(); ++i) {
    const auto& band = bands[i];
    auto& row = rows.emplace_back();
    row.start = std::clamp(slots.origin + (reverse ? slots.extent - band.end : band.start), 0.f, total);
    row.end = std::clamp(slots.origin + (reverse ? slots.extent - band.start : band.end), row.start, total);
    if (i && !reverse) row.before = std::max({inside, bands[i-1].after, band.before});
    if (reverse && i+1 < bands.size()) row.before = std::max({inside, band.after, bands[i+1].before});
    do {
      auto& item = row.items.emplace_back();
      item.children.push_back(groups.sources[first]);
      if (groups.parallel[first]) {
        item.nested_start = slots.origin + slots.items[first].border_start;
        item.nested_after = slots.items[first].end_margin;
      }
      merge_inside(item.points, groups, slots, first, first+1, total, inside);
      ++first;
    } while (groups.starts.empty() && first < slots.items.size() && !slots.items[first].first_on_line);
  }
  if (reverse) std::reverse(rows.begin(), rows.end());
  // Preserve the container's leading/trailing space. Only an actual
  // break *between* rows discards the adjoining gap.
  rows.front().start = 0;
  // The inner runs already consume their visible overflow. Preserve only
  // space up to the container edge, not any overflow beyond that edge.
  const float trailing = std::max(0.f, border_size - rows.back().end);
  for (auto& item : rows.back().items)
    if (item.nested_start) item.nested_after += trailing;
  rows.back().end = total;
}

} // namespace cgpui::flex_detail
