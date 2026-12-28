#include "editor_internal.hpp"
#include "editor_table_transfer_internal.hpp"
#include "table_internal.hpp"

#include <algorithm>

namespace cgpui::markdown {

std::size_t TableRange::line(std::size_t row) const {
  return first_line + row + (row != 0);
}

bool TableRange::contains(std::size_t physical_line, std::size_t column) const {
  if (physical_line < first_line || physical_line - first_line == 1) return false;
  const auto row = physical_line - first_line - (physical_line != first_line);
  const auto [top, bottom] = std::minmax(anchor_row, head_row);
  const auto [left, right] = std::minmax(anchor_column, head_column);
  return row >= top && row <= bottom && column >= left && column <= right;
}

std::optional<TableRange> Editor::table_range() const {
  return state_->selection.range;
}

bool Editor::State::select_range(TableRange range) {
  const auto area = detail::table_area(document, range);
  if (!area) return false;
  Selection next{};
  for (std::size_t i = 0; i < area->height; ++i) {
    const auto line = document.line(area->line(i));
    const auto fields = detail::fields_in(line, *area);
    if (!fields) return false;
    if (area->row + i == range.head_row) {
      const auto offset = document.line_start(area->line(i));
      const auto [begin, end] = (*fields)[range.head_column - area->column];
      next = {offset + begin, offset + end, range};
    }
  }
  // Do not feed a linear range spanning the intervening pipes, delimiter
  // and unselected cells to ordinary typing, composition or find/replace.
  selection = next;
  return true;
}

namespace {
std::optional<TableRange> start_range(const Editor& editor) {
  if (auto range = editor.table_range()) return range;
  const auto cell = editor.table_cell();
  if (!cell) return {};
  const auto table = detail::table_location(editor.document(), editor.head());
  return TableRange{table->first, cell->row, cell->column, cell->row, cell->column};
}
} // namespace

bool Editor::select_table_range(std::size_t target) {
  const auto& doc = document();
  if (target > doc.source().size()) return false;
  auto range = start_range(*this);
  const auto table = detail::table_location(doc, target);
  if (!range || !table || table->first != range->first_line ||
      doc.line(table->line).size() > detail::table_transfer_bytes || state_->snap(target) != target)
    return false;
  const auto cell = detail::cell_at(doc, target);
  if (!cell) return false;
  range->head_row = cell->row;
  range->head_column = cell->column;
  return state_->select_range(*range);
}

bool Editor::extend_table_range(int rows, int columns) {
  if (!((!rows && (columns == -1 || columns == 1)) ||
        (!columns && (rows == -1 || rows == 1)))) return false;
  auto range = start_range(*this);
  if (!range || (rows < 0 && !range->head_row) || (columns < 0 && !range->head_column)) return false;
  if (rows < 0) --range->head_row;
  if (rows > 0) ++range->head_row;
  if (columns < 0) --range->head_column;
  if (columns > 0) ++range->head_column;
  return state_->select_range(*range);
}

} // namespace cgpui::markdown
