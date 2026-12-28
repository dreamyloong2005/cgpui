#include "element_grid_layout_internal.hpp"

namespace cgpui {

bool GridContainment::independent() const {
  return layout || paint || container_type != GridSizeContainment::none;
}

bool GridContainment::contains_size(bool inline_axis) const {
  const auto applies = [inline_axis](GridSizeContainment v) {
    return v == GridSizeContainment::size ||
           (inline_axis && v == GridSizeContainment::inline_size);
  };
  return applies(size) || applies(container_type);
}

bool GridTemplate::shares_axis(bool columns_axis) const {
  return (columns_axis ? subgrid_columns : subgrid_rows) && !containment.independent();
}

namespace grid_detail {

// CSS Containment §3.1: the empty sizing pass still sees the authored
// tracks, gaps and box constraints. Freeze just the contained dimensions;
// actual children, including implicit tracks, are then laid out normally.
void contain_grid_size(const GridElement& root, LayoutInput& input, const Style& box) {
  const auto& grid = root.grid_template();
  if (!grid.containment.contains_size(true) || root.children().empty()) return;
  auto& lo = input.constraints.min_size;
  auto& hi = input.constraints.max_size;
  const bool horizontal = grid.writing_mode == GridWritingMode::horizontal_tb;
  const bool x = lo.width != hi.width && grid.containment.contains_size(horizontal);
  const bool y = lo.height != hi.height && grid.containment.contains_size(!horizontal);
  if (!x && !y) return;
  // A shared dimension already has tight constraints from subgrid_box.
  // Do not project items or publish a capture from this measurement.
  auto probe = input;
  probe.parent_tracks = nullptr;
  const GridElement empty(grid);
  const auto size = Layout(empty, probe, box).run().size;
  if (x) lo.width = hi.width = size.width;
  if (y) lo.height = hi.height = size.height;
}

} // namespace grid_detail
} // namespace cgpui
