#include "editor_internal.hpp"
#include "table_internal.hpp"

#include <algorithm>

namespace cgpui::markdown {

bool detail::valid_table_field(std::string_view line, TableField field, std::size_t previous) {
  if (previous > field.begin || field.begin > field.end || field.end > line.size()) return false;
  const auto boundary = [&](std::size_t from, std::size_t at) {
    if (from == at || cursor_restart(line, at)) return true;
    // A pipe can be part of a joined cluster. If it isn't a safe restart,
    // continue from the last proven endpoint, never from a guessed break.
    if (cursor_restart(line, at - 1)) from = at - 1;
    while (from < at) from = next_cursor(line, from);
    return from == at;
  };
  return boundary(previous, field.begin) && boundary(field.begin, field.end);
}

std::optional<TableCell> detail::cell_at(const Document& doc, std::size_t position) {
  const auto table = detail::table_location(doc, position);
  if (!table || table->line == table->first + 1) return {};
  const auto index = table->line - table->first;
  const auto offset = doc.line_start(table->line);
  const auto text = doc.line(table->line);
  detail::TableRow row(text);
  std::size_t column = 0;
  auto field = row.next();
  // A caret immediately before a separator ends the preceding cell.
  // Outer pipes and indentation belong to the nearest cell.
  while (field && position > offset + field->end) {
    const auto next = row.next();
    if (!next) break;
    field = next;
    ++column;
  }
  if (!field) return {};
  const auto [begin, end] = field->content(text);
  return TableCell{index ? index - 1 : 0, column, offset + begin, offset + end};
}

std::optional<TableCell> Editor::table_cell() const {
  return detail::cell_at(document(), head());
}

bool Editor::select_table_cell() {
  const auto cell = table_cell();
  return cell && select(cell->begin, cell->end);
}

bool Editor::move_table_cell(int direction) {
  if (direction != -1 && direction != 1) return false;
  const auto cell = table_cell();
  if (!cell) return false;
  const auto& doc = document();
  const auto table = detail::table_location(doc, head());
  auto line = table->line;
  auto column = cell->column;
  if (direction < 0) {
    if (column) --column;
    else {
      if (line == table->first) return false;
      line -= cell->row == 1 ? 2 : 1;
      column = detail::table_columns(doc.line(line)) - 1;
    }
  } else if (++column >= detail::table_columns(doc.line(line))) {
    line += cell->row ? 1 : 2;
    if (line > table->last) return false;
    column = 0;
  }
  const auto text = doc.line(line);
  const auto field = detail::table_field(text, column);
  if (!field) return false;
  const auto [begin, end] = field->content(text);
  const auto offset = doc.line_start(line);
  return select(offset + begin, offset + end);
}

bool Editor::remove_table_row() {
  const auto cell = table_cell();
  if (!cell || !cell->row) return false;
  const auto& doc = document();
  const auto table = detail::table_location(doc, head());
  const auto line = table->line;
  auto begin = doc.line_start(line);
  const auto end = doc.line_start(line + 1);
  // Preserve absence of a terminal newline by removing the break before
  // an unterminated final row instead of keeping it on the previous line.
  if (begin + doc.line(line).size() == end)
    begin = doc.line_start(line - 1) + doc.line(line - 1).size();
  // Don't silently remove a second, empty line by joining CR and LF.
  if (doc.source()[begin - 1] == '\r' && doc.source().substr(end).starts_with('\n')) return false;
  const auto target = line < table->last ? line + 1 : line - (cell->row == 1 ? 2 : 1);
  const auto text = doc.line(target);
  const auto column = std::min(cell->column, detail::table_columns(text) - 1);
  const auto field = detail::table_field(text, column);
  if (!field) return false;
  const auto offset = target > line ? begin : doc.line_start(target);
  const auto [left, right] = field->content(text);
  if (!detail::valid_table_field(text, {left, right})) return false;
  return state_->commit(begin, end, {}, {offset + left, offset + right});
}

} // namespace cgpui::markdown
