#pragma once

#include "cgpui/data_grid/grid.hpp"
#include "cgpui/viewport/axis_index.hpp"

#include <unordered_map>

namespace cgpui::data_grid_detail {

inline constexpr float gutter = 76;
inline constexpr float header = 34;
inline constexpr double min_width = 48;
inline constexpr double min_height = 20;

struct Slot {
  std::size_t index;
  float start; // Unclipped origin of the content.
  float low;
  float high;
};

struct Track {
  AxisIndex axis;
  std::size_t frozen = 0;
  double scroll = 0;
  double length = 0;
  std::vector<Slot> slots;

  void clamp();
  void reveal(std::size_t index);
  AxisAnchor anchor() const;
  void restore(AxisAnchor anchor);
  bool layout(float start, double available, std::size_t limit);
  const Slot* hit(float coordinate) const;
  const Slot* find(std::size_t index) const;
};

struct Drag {
  enum class Kind { select, column, width, height } kind;
  GridPosition start;
  Point origin;
  double extent = 0;
};

} // namespace cgpui::data_grid_detail

namespace cgpui {

struct DataGrid::State {
  GridDataSource& source;
  DataGridOptions options;
  GridQuery query;
  GridCellPainter painter;
  std::vector<GridColumn> columns;
  std::unordered_map<ColumnId, std::size_t> order;
  std::unordered_map<RowId, double> heights;
  data_grid_detail::Track x;
  data_grid_detail::Track y;
  std::optional<GridSelection> selection;
  std::optional<GridPosition> anchor;
  std::optional<GridPosition> active;
  Rect bounds;
  ElementId element;
  std::optional<data_grid_detail::Drag> drag;
  bool shift = false;
  bool preedit = false;
  bool cancel_drag = false;
  std::vector<RowId> row_keys;
  std::vector<ColumnId> column_keys;
  std::vector<std::string> cells;
  std::size_t requests = 0;
  std::size_t requested = 0;
  std::uint64_t query_generation = 0;
  bool ready = false;
  bool dirty = true;

  State(GridDataSource&, DataGridOptions, GridQuery);
  void rebuild_columns();
  std::optional<GridPosition> locate(GridKey key) const;
  void remap_selection();
  std::string summary() const;
  bool toggle_sort(DataGrid& grid, std::size_t column);
  bool keyboard(const KeyboardKey& key, DataGrid& grid, bool allow_commands);
  bool fetch(std::stop_token stop);
  bool read_block(std::span<const RowId> rows, std::span<const ColumnId> cols,
                  std::stop_token stop, std::vector<std::string>& result);
};

} // namespace cgpui
