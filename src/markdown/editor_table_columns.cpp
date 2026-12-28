#include "editor_internal.hpp"
#include "document_internal.hpp"
#include "table_internal.hpp"

#include <algorithm>

namespace cgpui::markdown {
namespace {

bool rewrite(std::string& out, std::string_view line, std::size_t width,
             std::size_t column, bool insert, bool delimiter, std::size_t& remaining) {
  detail::TableRow row(line);
  std::size_t count = 0;
  detail::TableField target{};
  while (const auto field = row.next()) {
    if (count == column) target = *field;
    ++count;
  }
  // Never pad or truncate ragged rows just to accommodate a column edit.
  if (count != width || column >= count) return false;
  auto [begin, end] = target;
  const bool left = begin && line[begin - 1] == '|';
  const bool right = end < line.size() && line[end] == '|';
  if (insert) {
    const std::string_view field = delimiter ? "| --- " : "|   ";
    const auto growth = field.size() + (right ? 0 : 2);
    if (growth > remaining) return false;
    remaining -= growth;
    out += line.substr(0, end);
    // A blank final field requires a closing pipe. Separate the new
    // opening pipe from any trailing backslash in the old last field.
    if (!right) out += ' ';
    out += field;
    if (!right) out += '|';
  } else {
    // On a borderless edge keep the exposed pipe as a new border. This
    // also protects blank cells, leading Markdown markers and 2 -> 1.
    if (left && right) {
      if (column) --begin;
      else ++end;
    }
    out += line.substr(0, begin);
  }
  out += line.substr(end);
  return true;
}

} // namespace

bool Editor::State::change_column(const TableCell& cell, bool insert) {
  const auto table = detail::table_location(document, selection.head);
  if (!table) return false;
  const auto begin = document.line_start(table->first);
  const auto end = document.line_start(table->last + 1);
  const auto bytes = end - begin;
  if (bytes > batch_bytes) return false;
  auto remaining = batch_bytes - bytes;
  const auto rows = table->last - table->first + 1;
  // Every inserted field adds at least four bytes, plus two more for
  // the rule. A borderless right edge may also need two bytes per row.
  if (insert && 4 * rows + 2 > remaining) return false;
  const auto width = detail::table_columns(document.line(table->first + 1));
  if (!insert && width <= 1) return false;
  const auto column = insert ? cell.column + 1 : std::min(cell.column, width - 2);
  std::string result;
  const auto growth = (cell.column + 1 == width ? 6 : 4) * rows + 2;
  result.reserve(bytes + (insert ? std::min(growth, remaining) : 0));
  Selection after{};
  for (auto i = table->first; i <= table->last; ++i) {
    const auto line = document.line(i);
    const auto offset = result.size();
    if (!rewrite(result, line, width, cell.column, insert, i == table->first + 1, remaining)) return false;
    const auto changed = std::string_view(result).substr(offset);
    // Removing the only later backtick can open a fence on any row.
    if (!insert && !detail::paragraph_line(changed)) return false;
    if (i == table->first && detail::promotes_previous_row(document, i, changed)) return false;
    if (i == table->line) {
      const auto field = detail::table_field(changed, column);
      if (!field) return false;
      const auto [a, b] = field->content(changed);
      if (!detail::valid_table_field(changed, {a, b})) return false;
      after = {begin + offset + a, begin + offset + b};
    }
    const auto eol = document.line_start(i) + line.size();
    result += document.source().substr(eol, document.line_start(i + 1) - eol);
  }
  // Every row was rectangular, only full fields and ASCII separators
  // changed, and neither line endings nor adjacent blocks can change.
  return commit(begin, end, result, after, Splice::checked_table);
}

bool Editor::insert_table_column() {
  const auto cell = table_cell();
  return cell && state_->change_column(*cell, true);
}

bool Editor::remove_table_column() {
  const auto cell = table_cell();
  return cell && state_->change_column(*cell, false);
}

} // namespace cgpui::markdown
