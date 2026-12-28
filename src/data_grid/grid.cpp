#include "grid_internal.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace cgpui {
using namespace data_grid_detail;

DataGrid::State::State(GridDataSource& data, DataGridOptions config, GridQuery initial)
    : source(data), options(config), query(std::move(initial)), columns(data.columns()),
      x{AxisIndex(columns.size(), 128), options.frozen_columns},
      y{AxisIndex(data.row_count(query), options.row_height), options.frozen_rows} {
  if (options.row_height < min_height || !options.max_cells)
    throw std::invalid_argument("Invalid DataGrid options");
  rebuild_columns();
}

void DataGrid::State::rebuild_columns() {
  order.clear();
  for (std::size_t i = 0; i < columns.size(); ++i) {
    const auto& c = columns[i];
    if (!c.id || !order.emplace(c.id, i).second || c.width < min_width ||
        !x.axis.resize(i, c.width)) throw std::invalid_argument("Invalid DataGrid column");
  }
}

DataGrid::DataGrid(GridDataSource& data, DataGridOptions options, GridQuery query)
    : state_(std::make_unique<State>(data, options, std::move(query))) {}
DataGrid::~DataGrid() = default;

std::size_t DataGrid::row_count() const { return state_->y.axis.count(); }
std::size_t DataGrid::column_count() const { return state_->columns.size(); }
const GridQuery& DataGrid::query() const { return state_->query; }

bool DataGrid::State::toggle_sort(DataGrid& grid, std::size_t index) {
  const auto& column = columns[index];
  if (!column.sortable) return false;
  auto next = query;
  next.descending = query.sort_by == column.id && !query.descending;
  next.sort_by = column.id;
  ++next.version;
  grid.set_query(std::move(next));
  return true;
}

void DataGrid::set_query(GridQuery query) {
  auto& s = *state_;
  auto pivot = s.y.anchor();
  const RowId top = pivot.index < row_count() ? s.source.row_id(s.query, pivot.index) : 0;
  AxisIndex next(s.source.row_count(query), s.options.row_height);
  for (const auto& [id, height] : s.heights) {
    if (auto row = s.source.row_index(query, id)) next.resize(*row, height);
  }
  if (top) pivot.index = s.source.row_index(query, top).value_or(pivot.index);
  s.query = std::move(query);
  ++s.query_generation;
  if (s.drag) s.cancel_drag = true;
  s.y.axis = std::move(next);
  s.y.restore(pivot);
  s.remap_selection();
  s.ready = false;
  s.dirty = true;
  s.cells.clear();
}

void DataGrid::freeze(std::size_t rows, std::size_t columns) {
  auto& s = *state_;
  if (s.drag) s.cancel_drag = true;
  s.y.frozen = rows;
  s.x.frozen = columns;
  s.ready = false;
}

bool DataGrid::resize_row(std::size_t row, double height) {
  auto& s = *state_;
  if (row >= row_count() || height < min_height) return false;
  const auto id = s.source.row_id(s.query, row);
  const auto pivot = s.y.anchor();
  if (!id || s.source.row_index(s.query, id) != row || !s.y.axis.resize(row, height)) return false;
  if (height == s.options.row_height) s.heights.erase(id);
  else s.heights[id] = height;
  s.y.restore(pivot);
  s.ready = false;
  return true;
}

bool DataGrid::resize_column(std::size_t column, double width) {
  auto& s = *state_;
  const auto pivot = s.x.anchor();
  if (width < min_width || !s.x.axis.resize(column, width)) return false;
  s.columns[column].width = width;
  s.x.restore(pivot);
  s.ready = false;
  return true;
}

bool DataGrid::move_column(std::size_t from, std::size_t to) {
  if (from >= column_count() || to >= column_count()) return false;
  if (from == to) return true;
  auto& s = *state_;
  const auto begin = s.columns.begin();
  if (from < to) std::rotate(begin + from, begin + from + 1, begin + to + 1);
  else std::rotate(begin + to, begin + from, begin + from + 1);
  s.rebuild_columns();
  if (s.drag) s.cancel_drag = true;
  s.remap_selection();
  s.ready = false;
  return true;
}

void DataGrid::scroll_to(double x, double y) {
  if (!std::isfinite(x) || !std::isfinite(y)) return;
  auto& s = *state_;
  s.x.scroll = x;
  s.y.scroll = y;
  s.x.clamp();
  s.y.clamp();
  s.ready = false;
}

} // namespace cgpui
