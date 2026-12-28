#include "element_grid_content_baseline_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::grid_detail {

// Grid 1 §10.6 / Grid 2 §11.6: sharing groups take priority. Without
// one, the published fallback selects the item BEFORE synthesis. Only
// the editor's draft prefers a later natural line to an earlier box.
std::optional<float> Layout::container_baseline(bool last) const {
  if (t_.containment.layout || plan_.items.empty()) return {};
  const bool width = !horizontal_;
  const auto edge = [last](const Item& item) { return last ? -item.rows.end() : item.rows.start; };
  const int row = edge(*std::ranges::min_element(plan_.items, {}, edge));
  const auto& participants = baseline_root_[width]->shifts_[width];
  std::optional<float> result;
  std::pair<int, int> best{4, 0};
  for (const auto& item : plan_.items) {
    if (edge(item) != row) continue;
    int priority = 2;
    if (participants.contains(item.element)) {
      const auto align = baseline_alignment(t_, *item.element, false);
      if (last == (align == GridAlign::last_baseline)) priority = 0;
      else if (item.rows.span == 1) priority = 1;
    }
    const int column = last ? -item.columns.end() : item.columns.start;
    // The plan already visits order-modified document order for ties.
    const auto better = [&](int rank) {
      const std::pair key{rank, column};
      return last ? key <= best : key < best;
    };
    if (item.shared) {
      const auto& line = item.shared->edge[width][last];
      if (line.priority < priority) {
        if (better(line.priority)) {
          best = {line.priority, column};
          result = item.flow_block_origin + line.offset;
        }
        continue;
      }
    }
    if (!better(priority)) continue;
    const auto bounds = item.element->layout_bounds();
    if (!bounds) continue;
    const auto* e = unwrap(item.element);
    const bool use_last = (last != (priority == 1)) !=
        reversed_baseline(t_, *item.element, false);
    const auto b = item_baseline(e, bounds->size, use_last, width);
    if (!b && priority == 2 && t_.baseline_fallback == GridBaselineFallback::prefer_natural) {
      priority = 3;
      if (!better(priority)) continue;
    }
    best = {priority, column};
    const float local = b ? *b : synthesize_baseline(e, bounds->size, width);
    result = local + item.flow_block_origin;
  }
  if (result)
    return scroll_baseline(root_, &style_, box_.outer, width, *result, host_ == GridLayoutHost::scrollport);
  return {};
}

} // namespace cgpui::grid_detail
