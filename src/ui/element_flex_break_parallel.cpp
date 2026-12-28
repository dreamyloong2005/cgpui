#include "element_flex_break_inside_internal.hpp"

#include "cgpui/ui/element_layout_nodes.hpp"

#include <algorithm>

namespace cgpui::flex_detail {

bool independent_flow(const FlexElement& child, const BreakBands& groups,
                      const FragmentSlots& slots, Axis parent) {
  const auto [main, cross] = axes(*child.css_style());
  const auto block = main.inline_axis ? cross : main;
  // The fragmentation root sets progression even for opposed writing
  // modes. Orthogonal flows have no block-axis slot projection here.
  if (block.horizontal != parent.horizontal) return false;
  const auto& p = child.grid_placement();
  if ((block.horizontal ? p.scrollable_x : p.scrollable_y).value_or(false)) return false;
  if (groups.starts.size() > 1 || std::find(groups.parallel.begin(), groups.parallel.end(), true) != groups.parallel.end())
    return true;
  if (!main.inline_axis) return false;
  // A singleton row can expose all its points in one serial stream.
  // Multiple siblings cannot share an internal cut of just one of them.
  for (std::size_t i = 0; i < slots.items.size(); ++i) {
    if (groups.interior[i].empty()) continue;
    if (!slots.items[i].first_on_line ||
        (i+1 < slots.items.size() && !slots.items[i+1].first_on_line)) return true;
  }
  return false;
}

} // namespace cgpui::flex_detail
