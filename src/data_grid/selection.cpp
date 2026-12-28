#include "grid_internal.hpp"

#include <algorithm>

namespace cgpui {

std::optional<GridPosition> DataGrid::State::locate(GridKey key) const {
  const auto col = order.find(key.column);
  const auto row = source.row_index(query, key.row);
  if (!row || *row >= y.axis.count() || col == order.end() ||
      source.row_id(query, *row) != key.row) return {};
  return GridPosition{*row, col->second};
}

void DataGrid::State::remap_selection() {
  if (!selection) return;
  active = locate(selection->active);
  anchor = locate(selection->anchor);
  if (!active) {
    selection.reset();
    anchor.reset();
    return;
  }
  if (!anchor) {
    anchor = active;
    selection->anchor = selection->active;
  }
  y.reveal(active->row);
  x.reveal(active->column);
}

bool DataGrid::select(GridPosition position, bool extend) {
  auto& s = *state_;
  const auto target = key_at(position);
  if (!target) return false;
  const GridKey key = *target;
  if (!extend || !s.selection) {
    s.selection = GridSelection{key, key};
    s.anchor = position;
  }
  s.selection->active = key;
  s.active = position;
  const auto x = s.x.scroll;
  const auto y = s.y.scroll;
  s.x.reveal(position.column);
  s.y.reveal(position.row);
  if (s.x.scroll != x || s.y.scroll != y) s.ready = false;
  return true;
}

std::optional<GridSelection> DataGrid::selection() const { return state_->selection; }
std::optional<GridPosition> DataGrid::active() const { return state_->active; }

bool DataGrid::selected(GridPosition p) const {
  const auto& s = *state_;
  if (!s.anchor || !s.active) return false;
  const auto within = [](auto value, auto a, auto b) {
    return value >= std::min(a, b) && value <= std::max(a, b);
  };
  return within(p.row, s.anchor->row, s.active->row) &&
         within(p.column, s.anchor->column, s.active->column);
}

} // namespace cgpui
