#include "table_internal.hpp"

namespace cgpui::markdown::detail {

TableField TableField::content(std::string_view line) const {
  const auto text = line.substr(begin, end - begin);
  const auto start = text.find_first_not_of(" \t");
  if (start == std::string_view::npos) {
    // A caret in a blank cell should leave padding on both sides.
    const auto middle = begin + text.size() / 2;
    return {middle, middle};
  }
  return {begin + start, begin + text.find_last_not_of(" \t") + 1};
}

TableRow::TableRow(std::string_view line)
    : line_(line.substr(0, line.find_last_not_of(" \t") + 1)), cursor_(0), pipe_(false) {
  if (line_.empty()) return;
  cursor_ = line_.find_first_not_of(" \t");
  if (line_[cursor_] == '|') {
    ++cursor_;
    pipe_ = true;
  }
}

std::optional<TableField> TableRow::next() {
  if (cursor_ >= line_.size()) return {};
  const auto start = cursor_;
  while (cursor_ < line_.size()) {
    const auto ch = line_[cursor_++];
    if (ch == '|') {
      pipe_ = true;
      return TableField{start, cursor_ - 1};
    }
    if (ch == '\\' && cursor_ < line_.size()) ++cursor_;
  }
  return TableField{start, cursor_};
}

bool TableRow::has_pipe() const { return pipe_; }

bool alignment_cell(std::string_view cell) {
  if (cell.starts_with(':')) cell.remove_prefix(1);
  if (cell.ends_with(':')) cell.remove_suffix(1);
  return cell.size() >= 3 && cell.find_first_not_of('-') == std::string_view::npos;
}

TableAlignment alignment_of(std::string_view cell) {
  if (cell.starts_with(':')) return cell.ends_with(':') ? TableAlignment::center : TableAlignment::left;
  return cell.ends_with(':') ? TableAlignment::right : TableAlignment::automatic;
}

std::size_t table_columns(std::string_view line, bool delimiter) {
  if (!line.contains('|')) return 0;
  TableRow row(line);
  std::size_t count = 0;
  while (const auto field = row.next()) {
    if (delimiter) {
      const auto [begin, end] = field->content(line);
      if (!alignment_cell(line.substr(begin, end - begin))) return 0;
    }
    ++count;
  }
  return row.has_pipe() ? count : 0;
}

std::optional<TableField> table_field(std::string_view line, std::size_t column) {
  TableRow row(line);
  while (const auto field = row.next()) {
    if (column == 0) return field;
    --column;
  }
  return {};
}

std::optional<TableLocation> table_location(const Document& doc, std::size_t head) {
  const auto line = doc.line_at(head);
  // An unterminated final row also owns a caret at EOF, but an empty
  // physical line after the last newline does not belong to the table.
  const auto block = doc.block_at(doc.line_start(line));
  if (!block || block->kind != BlockKind::table) return {};
  return TableLocation{doc.line_at(block->begin), doc.line_at(block->end - 1), line};
}

} // namespace cgpui::markdown::detail
