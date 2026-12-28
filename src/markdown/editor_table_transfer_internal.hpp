#pragma once

#include "table_internal.hpp"

namespace cgpui::markdown::detail {

constexpr std::size_t table_transfer_bytes = 1024 * 1024;
constexpr std::size_t table_transfer_cells = 4096;

// Coordinates in reading order. The original corners retain the direction
// of the gesture; columns is the width of the delimiter, not the selection.
struct TableArea {
  TableRange range;
  std::size_t row, column, height, width, columns;
  [[nodiscard]] std::size_t line(std::size_t i) const;
};

// An alignment change can grow the rule even when no selected cell changes.
[[nodiscard]] std::optional<TableArea> table_area(const Document& doc, TableRange range,
                                                 std::size_t rule_growth = 0);
// Return trimmed byte spans. Reject ragged rows and split graphemes.
[[nodiscard]] std::optional<std::vector<TableField>> fields_in(std::string_view text, const TableArea& area);

// Build one bounded replacement in reading order. Each caller writes just
// the field row; finish_row validates it and copies the untouched gap.
struct TablePatch {
  std::string text;
  std::size_t begin, end, anchor = 0, head = 0;

  TablePatch(const Document& doc, const TableArea& area);
  [[nodiscard]] bool append(std::string_view part);
  [[nodiscard]] bool finish_row(const Document& doc, const TableArea& area, std::size_t row);

 private:
  std::size_t offset_ = 0;
};

struct TableTsv {
  std::size_t width = 0;
  std::vector<std::string> values;
};

[[nodiscard]] std::optional<TableTsv> parse_table_tsv(std::string_view text);

} // namespace cgpui::markdown::detail
