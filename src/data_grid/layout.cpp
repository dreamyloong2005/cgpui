#include "grid_internal.hpp"

#include <cmath>

namespace cgpui {
using namespace data_grid_detail;

bool DataGrid::layout(Rect bounds, std::stop_token stop) {
  auto& s = *state_;
  s.bounds = bounds;
  const auto limit = s.options.max_cells;
  s.ready = !stop.stop_requested() &&
      std::isfinite(bounds.origin.x) && std::isfinite(bounds.origin.y) &&
      std::isfinite(bounds.size.width) && std::isfinite(bounds.size.height) &&
      s.x.layout(bounds.origin.x + gutter, bounds.size.width - gutter, limit) &&
      s.y.layout(bounds.origin.y + header, bounds.size.height - header, limit) &&
      (s.x.slots.empty() || s.y.slots.size() <= limit / s.x.slots.size()) &&
      s.fetch(stop);
  if (!s.ready) {
    s.x.slots.clear();
    s.y.slots.clear();
    s.cells.clear();
    s.dirty = true;
  }
  return s.ready;
}

GridMetrics DataGrid::metrics() const {
  const auto& s = *state_;
  return {s.x.scroll, s.y.scroll, s.y.slots.size(), s.x.slots.size(),
          s.cells.size(), s.requests, s.requested};
}

std::optional<GridPosition> DataGrid::hit_test(Point point) const {
  const auto& s = *state_;
  if (!s.ready || !contains(s.bounds, point)) return {};
  const auto* row = s.y.hit(point.y);
  const auto* col = s.x.hit(point.x);
  if (!row || !col) return {};
  return GridPosition{row->index, col->index};
}

std::optional<Rect> DataGrid::cell_rect(GridPosition position) const {
  const auto& s = *state_;
  if (!s.ready) return {};
  const auto* row = s.y.find(position.row);
  const auto* col = s.x.find(position.column);
  if (!row || !col) return {};
  return Rect{{col->low, row->low}, {col->high - col->low, row->high - row->low}};
}

std::optional<std::string_view> DataGrid::cell_text(GridPosition position) const {
  const auto& s = *state_;
  if (!s.ready) return {};
  const auto* row = s.y.find(position.row);
  const auto* col = s.x.find(position.column);
  if (!row || !col) return {};
  const auto index = (row - s.y.slots.data()) * s.x.slots.size() + (col - s.x.slots.data());
  return s.cells[index];
}

} // namespace cgpui
