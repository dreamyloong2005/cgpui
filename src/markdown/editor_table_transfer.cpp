#include "editor_table_transfer_internal.hpp"
#include "document_internal.hpp"
#include "editor_internal.hpp"

namespace cgpui::markdown {
namespace {

std::optional<detail::TableArea> destination(const Editor& editor, const detail::TableTsv& grid) {
  const auto& doc = editor.document();
  const auto height = grid.values.size() / grid.width;
  if (const auto range = editor.table_range()) {
    const auto area = detail::table_area(doc, *range);
    if (!area || (grid.values.size() != 1 && (height != area->height || grid.width != area->width)))
      return {};
    return area;
  }
  const auto cell = editor.table_cell();
  if (!cell) return {};
  const auto table = detail::table_location(doc, editor.head());
  if (!table) return {};
  return detail::table_area(doc, {table->first, cell->row, cell->column,
                                  cell->row + height - 1, cell->column + grid.width - 1});
}

bool escapes_pipe(std::string_view value) {
  std::size_t n = 0;
  while (n < value.size() && value[value.size() - n - 1] == '\\') ++n;
  return n % 2;
}

bool write_row(detail::TablePatch& patch, std::string_view line, std::span<const detail::TableField> fields,
               const detail::TableArea& area, std::size_t row, const detail::TableTsv& grid) {
  auto& out = patch.text;
  const auto offset = out.size();
  std::size_t cursor = 0;
  bool left_blank = false;
  for (std::size_t j = 0; j < fields.size(); ++j) {
    const auto [begin, end] = fields[j];
    const auto& value = grid.values[grid.values.size() == 1 ? 0 : row * area.width + j];
    if (!patch.append(line.substr(cursor, begin - cursor)) || !patch.append(value)) return false;
    if (end < line.size() && line[end] == '|' && escapes_pipe(value) && !patch.append(" ")) return false;
    if (value.find_first_not_of(' ') == value.npos) {
      if (!j) left_blank = true;
      // An empty right edge would otherwise turn the preceding separator
      // into the closing border and drop a column.
      if (area.column + j + 1 == area.columns && end == line.find_last_not_of(" \t") + 1 &&
          !patch.append("|")) return false;
    }
    cursor = end;
  }
  if (!patch.append(line.substr(cursor))) return false;
  // Keep borderless markup unless the first field would vanish or the
  // row would be parsed as a heading, fence, quote or list.
  if (!area.column && line[line.find_first_not_of(" \t")] != '|' &&
      (left_blank || !detail::paragraph_line(std::string_view(out).substr(offset)))) {
    if (out.size() == detail::table_transfer_bytes) return false;
    out.insert(offset + fields.front().begin, 1, '|');
  }
  return true;
}

} // namespace

bool Editor::paste_table_range(std::string_view text) {
  const auto grid = detail::parse_table_tsv(text);
  if (!grid) return false;
  const auto area = destination(*this, *grid);
  if (!area) return false;
  const auto& doc = document();
  detail::TablePatch patch(doc, *area);
  for (std::size_t i = 0; i < area->height; ++i) {
    const auto line = doc.line(area->line(i));
    const auto fields = detail::fields_in(line, *area);
    if (!fields || !write_row(patch, line, *fields, *area, i, *grid) ||
        !patch.finish_row(doc, *area, i)) return false;
  }
  return state_->commit(patch.begin, patch.end, patch.text, {patch.anchor, patch.head, area->range});
}

bool Editor::clear_table_range() {
  return table_range() && paste_table_range({});
}

} // namespace cgpui::markdown
