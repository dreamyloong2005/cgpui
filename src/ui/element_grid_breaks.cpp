#include "cgpui/ui/grid_layout.hpp"
#include "element_grid_breaks_internal.hpp"

#include <algorithm>

namespace cgpui {

GridBreak grid_detail::effective_break(GridBreak value, GridFragmentainer host) {
  using B = GridBreak;
  using F = GridFragmentainer;
  switch (value) {
    case B::automatic: case B::force: case B::avoid: return value;
    case B::all: return B::force;
    case B::avoid_column: return host == F::column ? B::avoid : B::automatic;
    case B::avoid_page: return host == F::page ? B::avoid : B::automatic;
    case B::avoid_region: return host == F::region ? B::avoid : B::automatic;
    case B::column: return host == F::column ? B::force : B::automatic;
    case B::region: return host == F::region ? B::force : B::automatic;
    default: return host == F::page ? B::force : B::automatic;
  }
}

bool grid_detail::avoid_inside(const GridBreaks& rules, GridFragmentainer host) {
  return rules.avoid_inside || effective_break(rules.inside, host) == GridBreak::avoid;
}

std::vector<GridBreak> GridLayout::break_points(GridFragmentainer host, bool columns_axis) const {
  using grid_detail::effective_break;
  const auto count = (columns_axis ? columns : rows).sizes.size();
  std::vector<GridBreak> points(count + 1);
  points.front() = effective_break(container_breaks.before, host);
  points.back() = std::max(points.back(), effective_break(container_breaks.after, host));
  int open = grid_detail::avoid_inside(container_breaks, host);
  if (item_breaks.empty() && !open) return points;
  // Accumulate open spans instead of visiting every track of every item.
  std::vector<int> spans(count + 1);
  for (const auto& item : item_breaks) {
    if (item.axis == (columns_axis ? GridBreakAxis::rows : GridBreakAxis::columns)) continue;
    const int from = columns_axis ? item.column_start : item.row_start;
    const int to = columns_axis ? item.column_end : item.row_end;
    if (from < 0 || from >= to || static_cast<std::size_t>(to) > count) return {};
    const auto& b = item.rules;
    points[from] = std::max(points[from], effective_break(b.before, host));
    points[to] = std::max(points[to], effective_break(b.after, host));
    if (grid_detail::avoid_inside(b, host)) {
      ++spans[from + 1];
      --spans[to];
    }
  }
  for (std::size_t i = 1; i < count; ++i) {
    open += spans[i];
    if (open && points[i] == GridBreak::automatic) points[i] = GridBreak::avoid;
  }
  return points;
}

} // namespace cgpui
