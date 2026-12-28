#include "editor_table_transfer_internal.hpp"
#include "editor_internal.hpp"
#include "cgpui/core/utf8.hpp"

#include <algorithm>

namespace cgpui::markdown {
namespace detail {

std::size_t TableArea::line(std::size_t i) const { return range.line(row + i); }

std::optional<TableArea> table_area(const Document& doc, TableRange range, std::size_t rule_growth) {
  const auto table = table_location(doc, doc.line_start(range.first_line));
  if (!table || table->first != range.first_line) return {};
  const auto [top, bottom] = std::minmax(range.anchor_row, range.head_row);
  const auto [left, right] = std::minmax(range.anchor_column, range.head_column);
  const auto rule = doc.line(table->first + 1);
  if (bottom >= table->last - table->first || rule_growth > table_transfer_bytes ||
      rule.size() > table_transfer_bytes - rule_growth) return {};
  const auto columns = table_columns(rule);
  if (right >= columns) return {};
  const TableArea area{range, top, left, bottom - top + 1, right - left + 1, columns};
  const auto growth = !top && bottom ? rule_growth : 0;
  if (area.height > table_transfer_cells / area.width ||
      doc.line_start(area.line(area.height - 1) + 1) - doc.line_start(area.line(0)) > table_transfer_bytes - growth)
    return {};
  return area;
}

std::optional<std::vector<TableField>> fields_in(std::string_view text, const TableArea& area) {
  TableRow row(text);
  std::vector<TableField> fields;
  fields.reserve(area.width);
  std::size_t i = 0;
  while (const auto field = row.next()) {
    if (i >= area.column && fields.size() < area.width) {
      const auto span = field->content(text);
      if (!valid_table_field(text, span, fields.empty() ? 0 : fields.back().end)) return {};
      fields.push_back(span);
    }
    ++i;
  }
  if (!row.has_pipe() || i != area.columns || fields.size() != area.width) return {};
  return fields;
}

std::optional<TableTsv> parse_table_tsv(std::string_view text) {
  if (text.size() > table_transfer_bytes || text.contains('\0') || !utf8::valid(text)) return {};
  TableTsv grid;
  std::size_t width = 0, bytes = 0;
  for (;;) {
    if (grid.values.size() == table_transfer_cells) return {};
    const auto stop = text.find_first_of("\t\r\n");
    auto& value = grid.values.emplace_back();
    bool escaped = false;
    for (const auto c : text.substr(0, stop)) {
      // Retain raw Markdown (including already escaped pipes), but do
      // not let a bare pipe from a spreadsheet introduce a new column.
      if (c == '|' && !escaped) {
        if (++bytes > table_transfer_bytes) return {};
        value += '\\';
      }
      if (++bytes > table_transfer_bytes) return {};
      value += c;
      escaped = c == '\\' && !escaped;
    }
    ++width;
    if (stop == text.npos || text[stop] != '\t') {
      if (grid.width && width != grid.width) return {};
      grid.width = width;
      width = 0;
    }
    if (stop == text.npos) break;
    text.remove_prefix(stop + (text.substr(stop).starts_with("\r\n") ? 2 : 1));
    // A trailing newline terminates a row; a trailing tab starts a field.
    if (text.empty() && !width) break;
  }
  return grid;
}

} // namespace detail

std::optional<std::string> Editor::copy_table_range() const {
  const auto range = table_range();
  if (!range) return {};
  const auto area = detail::table_area(document(), *range);
  if (!area) return {};
  std::string out;
  for (std::size_t i = 0; i < area->height; ++i) {
    const auto line = document().line(area->line(i));
    const auto fields = detail::fields_in(line, *area);
    if (!fields) return {};
    if (i) out += '\n';
    for (std::size_t j = 0; j < fields->size(); ++j) {
      const auto [begin, end] = (*fields)[j];
      const auto value = line.substr(begin, end - begin);
      if (value.contains('\t') || value.contains('\0')) return {};
      if (j) out += '\t';
      out += value;
    }
  }
  // Disambiguate an empty last cell in a one-column selection from a
  // final record terminator. A single empty cell is the empty string.
  if (out.ends_with('\n')) out += '\n';
  if (out.size() > detail::table_transfer_bytes) return {};
  return out;
}

} // namespace cgpui::markdown
