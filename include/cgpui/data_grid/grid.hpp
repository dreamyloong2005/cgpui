#pragma once

#include "cgpui/data_grid/cell.hpp"
#include "cgpui/ui/widget_tree.hpp"
#include "cgpui/ui/workbench_theme.hpp"

#include <memory>
#include <string_view>

namespace cgpui {

struct GridPosition {
  std::size_t row = 0;
  std::size_t column = 0;
};

struct GridSelection {
  GridKey anchor;
  GridKey active;
};

struct DataGridOptions {
  double row_height = 30;
  std::size_t frozen_rows = 0;
  std::size_t frozen_columns = 0;
  std::size_t max_cells = 65'536;
  // Only for sources with immutable cell values within a query version.
  bool reuse_overlap = false;
};

struct GridMetrics {
  double scroll_x = 0;
  double scroll_y = 0;
  std::size_t visible_rows = 0;
  std::size_t visible_columns = 0;
  std::size_t resident_cells = 0;
  std::size_t requests = 0;
  std::size_t requested_cells = 0;
};

// Source outlives the widget. Mutate on the UI thread, then layout before
// painting or hit testing. Selection uses key lookup, not cell reads.
class DataGrid {
 public:
  explicit DataGrid(GridDataSource& source, DataGridOptions options = {}, GridQuery query = {});
  ~DataGrid();

  [[nodiscard]] std::size_t row_count() const;
  [[nodiscard]] std::size_t column_count() const;
  [[nodiscard]] const GridQuery& query() const;
  void set_query(GridQuery query);
  void freeze(std::size_t rows, std::size_t columns);
  bool resize_row(std::size_t row, double height);
  bool resize_column(std::size_t column, double width);
  bool move_column(std::size_t from, std::size_t to);
  void scroll_to(double x, double y);
  bool select(GridPosition position, bool extend = false);
  [[nodiscard]] std::optional<GridSelection> selection() const;
  [[nodiscard]] std::optional<GridPosition> active() const;
  [[nodiscard]] bool selected(GridPosition position) const;
  [[nodiscard]] std::optional<GridKey> key_at(GridPosition position) const;
  [[nodiscard]] std::optional<GridPosition> position_of(GridKey key) const;
  [[nodiscard]] bool editable(GridKey key) const;
  void set_cell_painter(GridCellPainter painter);
  void invalidate_visible();
  // Patch the resident snapshot only. Update the source before calling.
  bool patch(GridKey key, std::string value);

  [[nodiscard]] bool layout(Rect bounds, std::stop_token stop = {});
  [[nodiscard]] GridMetrics metrics() const;
  [[nodiscard]] std::optional<GridPosition> hit_test(Point point) const;
  [[nodiscard]] std::optional<Rect> cell_rect(GridPosition position) const;
  // The string view is borrowed until the next layout or mutation.
  [[nodiscard]] std::optional<std::string_view> cell_text(GridPosition position) const;
  void append_elements(WidgetTreeBuilder& builder, WidgetTreeBuilder::NodeHandle parent,
                       bool request_focus = false);
  void paint(PaintList& list, const WorkbenchTheme& theme) const;
  [[nodiscard]] bool has_focus(const WindowRuntimeContext& cx) const;
  EventResult handle_event(const PlatformEvent& event, const WindowRuntimeContext& cx);

 private:
  struct State;
  std::unique_ptr<State> state_;
};

} // namespace cgpui
