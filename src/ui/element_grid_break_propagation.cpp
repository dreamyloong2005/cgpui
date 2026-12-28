#include "element_grid_break_propagation_internal.hpp"
#include "element_grid_layout_internal.hpp"
#include "element_grid_fragment_sources_internal.hpp"

#include <algorithm>

namespace cgpui::grid_detail {

// Contain §3.2: a forced edge can be internal on the other axis.
// Apply this before publishing to either a direct host or a parent Grid.
void contain_breaks(GridLayout& result, const GridContainment& containment) {
  if (!containment.layout || result.item_breaks.empty()) return;
  const auto edge = [](GridBreak value) {
    using B = GridBreak;
    return value == B::avoid || value == B::avoid_page || value == B::avoid_column ||
           value == B::avoid_region ? value : B::automatic;
  };
  std::vector<GridItemBreaks> filtered;
  for (const auto& item : result.item_breaks) {
    for (bool cols : {false, true}) {
      if (item.axis == (cols ? GridBreakAxis::rows : GridBreakAxis::columns)) continue;
      auto& copy = filtered.emplace_back(item);
      copy.axis = cols ? GridBreakAxis::columns : GridBreakAxis::rows;
      if ((cols ? item.column_start : item.row_start) == 0) copy.rules.before = edge(item.rules.before);
      const auto count = (cols ? result.columns : result.rows).sizes.size();
      if ((cols ? item.column_end : item.row_end) == static_cast<int>(count)) copy.rules.after = edge(item.rules.after);
    }
  }
  result.item_breaks.swap(filtered);
}

void BreakCapture::propagate() const {
  const auto* inner = binding_.snapshot;
  if (!outer_ || !inner) return;
  if (flow_) {
    const auto found = flow_->nested.find(binding_.owner);
    if (found == flow_->nested.end()) return;
    auto& layout = found->second.layout;
    layout.writing_mode = inner->writing_mode;
    layout.rtl = inner->rtl;
    layout.content = inner->content;
    layout.rows = inner->rows;
    layout.columns = inner->columns;
    layout.item_breaks = inner->item_breaks;
    layout.row_breaks = inner->row_breaks;
    layout.container_breaks = inner->container_breaks;
    layout.monolithic = inner->monolithic;
  }
  if (inner->item_breaks.empty()) return;
  const bool orthogonal = binding_.spec->horizontal !=
                          (inner->writing_mode == GridWritingMode::horizontal_tb);
  const auto rows = binding_.row_range, cols = binding_.column_range;
  for (bool columns : {false, true}) {
    for (const auto& edge : grid_edges(*inner, columns))
      outer_->item_breaks.push_back({rows.start, rows.end(), cols.start, cols.end(), edge,
                                     columns != orthogonal ? GridBreakAxis::columns : GridBreakAxis::rows});
  }
}

} // namespace cgpui::grid_detail
