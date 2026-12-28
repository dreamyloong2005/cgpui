#include "editor_table_transfer_internal.hpp"
#include "document_internal.hpp"

namespace cgpui::markdown::detail {

TablePatch::TablePatch(const Document& doc, const TableArea& area)
    : begin(doc.line_start(area.line(0))), end(doc.line_start(area.line(area.height - 1) + 1)) {
  text.reserve(end - begin);
}

bool TablePatch::append(std::string_view part) {
  if (part.size() > table_transfer_bytes - text.size()) return false;
  text += part;
  return true;
}

bool TablePatch::finish_row(const Document& doc, const TableArea& area, std::size_t row) {
  const auto index = area.line(row);
  const auto& range = area.range;
  const auto line = std::string_view(text).substr(offset_);
  // Check the combined edit, not each replacement in isolation: removing
  // markers in several fields can expose a delimiter or a block prefix.
  if (!paragraph_line(line) || (index == range.first_line && promotes_previous_row(doc, index, line)))
    return false;
  const auto fields = fields_in(line, area);
  if (!fields) return false;
  if (area.row + row == range.head_row) {
    const auto [a, b] = (*fields)[range.head_column - area.column];
    anchor = begin + offset_ + a;
    head = begin + offset_ + b;
  }
  const auto from = doc.line_start(index) + doc.line(index).size();
  const auto until = row + 1 < area.height ? doc.line_start(area.line(row + 1)) : end;
  if (!append(doc.source().substr(from, until - from))) return false;
  offset_ = text.size();
  return true;
}

} // namespace cgpui::markdown::detail
