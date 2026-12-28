#include "element_grid_page_sequence_internal.hpp"

namespace cgpui {
namespace {

bool side(GridBreak value) {
  using B = GridBreak;
  return value == B::left || value == B::right || value == B::recto || value == B::verso;
}

} // namespace

std::vector<GridBreak> grid_page_sides(const GridLayout& layout, bool columns) {
  const auto count = (columns ? layout.columns : layout.rows).sizes.size();
  std::vector<GridBreak> sides(count + 1);
  const auto assign = [&](int line, GridBreak value) {
    if (line >= 0 && static_cast<std::size_t>(line) <= count && side(value)) sides[line] = value;
  };
  // CSS Break §4.3: a later side wins. Apply after first, then before
  // on the following track. Within a track retain the Grid's flow order.
  for (bool before : {false, true}) {
    if (before) assign(0, layout.container_breaks.before);
    else assign(static_cast<int>(count), layout.container_breaks.after);
    for (const auto& item : layout.item_breaks) {
      if (item.axis == (columns ? GridBreakAxis::rows : GridBreakAxis::columns)) continue;
      if (before) assign(columns ? item.column_start : item.row_start, item.rules.before);
      else assign(columns ? item.column_end : item.row_end, item.rules.after);
    }
  }
  return sides;
}

namespace grid_detail {

GridPageSequence resolve_sequence(GridPageSequence sequence, const GridLayout& root) {
  if (!sequence.recto_left)
    sequence.recto_left = root.writing_mode == GridWritingMode::horizontal_tb
        ? root.rtl : grid_block_reversed(root.writing_mode);
  return sequence;
}

PageSides::PageSides(GridPageSequence pages, const GridLayout& layout, bool columns, GridFragmentainer host)
    : sequence(resolve_sequence(pages, layout)) {
  if (host == GridFragmentainer::page && !layout.item_breaks.empty())
    sides = grid_page_sides(layout, columns);
}

std::size_t PageSides::destination(std::size_t line, std::size_t next) const {
  if (line >= sides.size() || !side(sides[line])) return next;
  // §3.1: a forced break to recto/verso or left/right takes one or two
  // pages. Count physical pages from the host, not from a nested item.
  const auto target = sides[line];
  const bool recto = target == GridBreak::recto ||
      target == (*sequence.recto_left ? GridBreak::left : GridBreak::right);
  const bool next_recto = sequence.first_recto != (next % 2 == 1);
  return next + (next_recto != recto);
}

} // namespace grid_detail
} // namespace cgpui
