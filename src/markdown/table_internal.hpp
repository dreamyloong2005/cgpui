#pragma once

#include "cgpui/markdown/editor.hpp"

namespace cgpui::markdown::detail {

// A field's half-open offsets are relative to its physical source line.
// Padding belongs to the field; pipes, indentation and line breaks do not.
struct TableField {
  std::size_t begin, end;
  [[nodiscard]] TableField content(std::string_view line) const;
};

// The previous endpoint, if supplied, must already be a grapheme boundary.
[[nodiscard]] bool valid_table_field(std::string_view line, TableField field, std::size_t previous = 0);

// The parser, preview and editing commands must agree on escaped pipes
// and optional borders. Scan incrementally; no array of cells per row.
class TableRow {
 public:
  explicit TableRow(std::string_view line);
  [[nodiscard]] std::optional<TableField> next();
  [[nodiscard]] bool has_pipe() const;

 private:
  std::string_view line_;
  std::size_t cursor_;
  bool pipe_;
};

[[nodiscard]] bool alignment_cell(std::string_view trimmed);
// Call only for a validated, trimmed delimiter field.
[[nodiscard]] TableAlignment alignment_of(std::string_view trimmed);
[[nodiscard]] std::size_t table_columns(std::string_view line, bool delimiter = false);
[[nodiscard]] std::optional<TableField> table_field(std::string_view line, std::size_t column);

struct TableLocation {
  std::size_t first, last, line; // Inclusive physical line indices.
};

[[nodiscard]] std::optional<TableLocation> table_location(const Document& doc, std::size_t head);
[[nodiscard]] std::optional<TableCell> cell_at(const Document& doc, std::size_t position);

} // namespace cgpui::markdown::detail
