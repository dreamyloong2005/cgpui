#include "element_grid_wrapper_breaks_internal.hpp"
#include "element_grid_block_breaks_internal.hpp"

#include <algorithm>
#include <ranges>
#include <set>

namespace cgpui::grid_detail {
namespace {

// Stop at each Grid: its own final placement pass handles deeper items.
// Ignore custom widgets, out-of-flow descendants and other layout models.
void collect(std::unique_ptr<WrapperBreaks>& result, const Element& element, bool horizontal) {
  const auto* block = break_stack(element);
  if (!block) return;
  if (const auto mode = element.grid_placement().writing_mode)
    horizontal = *mode == GridWritingMode::horizontal_tb;
  for (const auto& child : block->children()) {
    if (!child || child->position() != Position::relative) continue;
    if (dynamic_cast<const GridElement*>(child.get())) {
      if (!result) result = std::make_unique<WrapperBreaks>();
      result->grids[child.get()].horizontal = horizontal;
    } else collect(result, *child, horizontal);
  }
}

} // namespace

// Grid §13: only first-track before / last-track after escape a Grid.
// Keep the last occurrence of a page side in order-modified flow order.
std::vector<GridBreaks> grid_edges(const GridLayout& inner, bool columns) {
  const auto& axis = columns ? inner.columns : inner.rows;
  if (axis.stacking || axis.sizes.empty()) return {};
  std::vector<GridBreaks> result;
  std::set<std::pair<GridBreak, GridBreak>> seen;
  for (const auto& item : std::views::reverse(inner.item_breaks)) {
    if (item.axis == (columns ? GridBreakAxis::rows : GridBreakAxis::columns)) continue;
    const auto start = columns ? item.column_start : item.row_start;
    const auto end = columns ? item.column_end : item.row_end;
    const auto before = start == 0 ? item.rules.before : GridBreak::automatic;
    const auto after = end == static_cast<int>(axis.sizes.size()) ? item.rules.after : GridBreak::automatic;
    if ((before != GridBreak::automatic || after != GridBreak::automatic) && seen.emplace(before, after).second)
      result.push_back({before, after});
  }
  std::ranges::reverse(result);
  return result;
}

std::unique_ptr<WrapperBreaks> wrapper_breaks(const ParentTracks& binding) {
  std::unique_ptr<WrapperBreaks> result;
  if (binding.subject) collect(result, *binding.subject, binding.spec->horizontal);
  return result;
}

WrapperBreaks::Entry* WrapperBreaks::find(const Element& child) {
  const auto it = grids.find(&child);
  return it == grids.end() ? nullptr : &it->second;
}

LayoutOutput WrapperBreaks::Entry::capture(const GridLayout& layout) {
  edges = grid_edges(layout, horizontal != (layout.writing_mode == GridWritingMode::horizontal_tb));
  return layout.box;
}

void WrapperBreaks::append(GridLayout& out, const Element& child, GridItemBreaks range,
                           bool before, bool after) const {
  const auto it = grids.find(&child);
  if (it == grids.end()) return;
  for (const auto& rules : it->second.edges) {
    range.rules = {before ? rules.before : GridBreak::automatic, after ? rules.after : GridBreak::automatic};
    if (range.rules.before != GridBreak::automatic || range.rules.after != GridBreak::automatic)
      out.item_breaks.push_back(range);
  }
}

} // namespace cgpui::grid_detail
