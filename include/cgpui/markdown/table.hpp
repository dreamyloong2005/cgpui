#pragma once

#include <cstddef>

namespace cgpui::markdown {

// Zero-based within the table. The header is row 0; the alignment rule
// is not a row. [begin, end) selects raw content without surrounding padding.
struct TableCell {
  std::size_t row, column, begin, end;
  bool operator==(const TableCell&) const = default;
};

enum class TableAlignment { automatic, left, center, right };

// A directed, inclusive rectangle in one table. first_line is the absolute
// physical line of the header. Only the head cell is the linear selection.
struct TableRange {
  std::size_t first_line, anchor_row, anchor_column, head_row, head_column;
  [[nodiscard]] std::size_t line(std::size_t row) const;
  [[nodiscard]] bool contains(std::size_t physical_line, std::size_t column) const;
  bool operator==(const TableRange&) const = default;
};

} // namespace cgpui::markdown
