#include "cgpui/ui/grid_lane_geometry.hpp"
#include "element_grid_layout_internal.hpp"
#include "element_grid_lanes_internal.hpp"

#include <cmath>

namespace cgpui {

// Grid 3 §4.4 floors the packing contribution at zero, not the painted
// border box. Preserve the margin at the actual filling edge on either
// entry path, including a reversed flow in a vertical writing mode.
void grid_detail::resolve_lane_edges(const GridTemplate& grid, const Element& item, bool columns,
                                     bool fill_reverse, float breadth, float stacking_extent) {
  Layout::resolve_item_edges(item, columns ? breadth : stacking_extent, true);
  const bool horizontal = grid.writing_mode == GridWritingMode::horizontal_tb;
  const bool stack_x = horizontal != columns;
  const bool rx = grid.axis_reversed(horizontal);
  const bool ry = grid.axis_reversed(!horizontal);
  const Size area = stack_x ? Size{stacking_extent, breadth} : Size{breadth, stacking_extent};
  Layout::fit_signed_margins(item, area,
      rx != (stack_x && fill_reverse), ry != (!stack_x && fill_reverse));
}

Result<Rect> place_grid_lane_item(const GridTemplate& grid, const GridLaneLayout& layout,
    std::size_t index, Element& item, Size outer, Point offset) {
  auto bounds = grid_lane_margin_box(grid, layout, index, item.grid_placement(), outer);
  if (!bounds) return bounds;
  const float basis = layout.columns ? layout.areas[index].grid_size : layout.stacking_extent;
  if (!std::isfinite(basis) || basis < 0 || !std::isfinite(offset.x) || !std::isfinite(offset.y))
    return std::unexpected(Error{ErrorCode::invalid_argument, "invalid lane placement"});
  grid_detail::resolve_lane_edges(grid, item, layout.columns, layout.fill_reverse,
                                  layout.areas[index].grid_size, layout.stacking_extent);
  bounds->origin.x += offset.x;
  bounds->origin.y += offset.y;
  if (!std::isfinite(bounds->origin.x) || !std::isfinite(bounds->origin.y))
    return std::unexpected(Error{ErrorCode::invalid_argument, "nonfinite lane origin"});
  (void)item.layout({.constraints = {outer, outer}});
  item.place_layout(*bounds);
  return bounds;
}

} // namespace cgpui
