#include "grid_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui {

std::optional<GridKey> DataGrid::key_at(GridPosition p) const {
  const auto& s = *state_;
  if (p.row >= row_count() || p.column >= column_count()) return {};
  const auto id = s.source.row_id(s.query, p.row);
  if (!id || s.source.row_index(s.query, id) != p.row) return {};
  return GridKey{id, s.columns[p.column].id};
}

std::optional<GridPosition> DataGrid::position_of(GridKey key) const {
  return state_->locate(key);
}

bool DataGrid::editable(GridKey key) const {
  const auto pos = position_of(key);
  return pos && !state_->columns[pos->column].read_only;
}

void DataGrid::invalidate_visible() {
  state_->ready = false;
  state_->dirty = true;
  ++state_->query_generation;
}

bool DataGrid::patch(GridKey key, std::string value) {
  auto& s = *state_;
  if (s.dirty) return false;
  // Cached keys still address the previous block between a scroll or column
  // move and the next layout. Update that block too, before overlap reuse.
  const auto row = std::ranges::find(s.row_keys, key.row);
  const auto col = std::ranges::find(s.column_keys, key.column);
  if (row == s.row_keys.end() || col == s.column_keys.end()) return false;
  s.cells[(row - s.row_keys.begin()) * s.column_keys.size() + (col - s.column_keys.begin())] =
      std::move(value);
  return true;
}

void DataGrid::set_cell_painter(GridCellPainter painter) {
  state_->painter = std::move(painter);
}

} // namespace cgpui
