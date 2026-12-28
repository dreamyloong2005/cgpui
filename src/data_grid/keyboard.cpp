#include "grid_internal.hpp"

#include <algorithm>

namespace cgpui {
using namespace data_grid_detail;

bool DataGrid::State::keyboard(const KeyboardKey& key, DataGrid& grid, bool allow_commands) {
  if (key.action != KeyAction::pressed || key.modifiers.alt ||
      !grid.row_count() || !grid.column_count()) return false;
  if (key.key_code == 13) {
    const auto& m = key.modifiers;
    if (!allow_commands || !active || key.repeated || m.shift || m.control == m.super) return false;
    return toggle_sort(grid, active->column);
  }
  const auto code = key.key_code;
  if (code == 'S' || code == 'M' || code == 'W' || code == 'H') {
    if (!allow_commands || !active || key.repeated || key.modifiers.control || key.modifiers.super)
      return false;
    const auto [row, col] = *active;
    const bool reverse = key.modifiers.shift;
    if (code == 'S') return !reverse && toggle_sort(grid, col);
    if (code == 'M') {
      if (reverse ? col == 0 : col + 1 == columns.size()) return false;
      return grid.move_column(col, reverse ? col - 1 : col + 1);
    }
    if (code == 'W') {
      const auto width = std::max(min_width, x.axis.extent(col) + (reverse ? -8 : 8));
      if (!grid.resize_column(col, width)) return false;
    } else {
      const auto height = std::max(min_height, y.axis.extent(row) + (reverse ? -4 : 4));
      if (!grid.resize_row(row, height)) return false;
    }
    x.reveal(col);
    y.reveal(row);
    return true;
  }
  auto next = active.value_or(GridPosition{});
  const auto last = grid.row_count() - 1;
  const auto right = grid.column_count() - 1;
  const auto page = std::max(1.0, y.length - y.axis.offset(y.frozen));
  switch (key.key_code) {
    case 33: next.row = y.axis.index_at(y.axis.offset(next.row) - page); break;
    case 34: next.row = std::min(last, y.axis.index_at(y.axis.offset(next.row) + page)); break;
    case 35: next.column = right; if (key.modifiers.control) next.row = last; break;
    case 36: next.column = 0; if (key.modifiers.control) next.row = 0; break;
    case 37: if (next.column) --next.column; break;
    case 38: if (next.row) --next.row; break;
    case 39: next.column = std::min(next.column + 1, right); break;
    case 40: next.row = std::min(next.row + 1, last); break;
    default: return false;
  }
  if (key.key_code == 36) {
    x.scroll = 0;
    if (key.modifiers.control) y.scroll = 0;
    ready = false;
  }
  return grid.select(next, key.modifiers.shift);
}

} // namespace cgpui
