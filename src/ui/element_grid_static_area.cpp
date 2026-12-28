#include "element_grid_layout_internal.hpp"
#include "element_grid_static_area_internal.hpp"

namespace cgpui {
namespace grid_detail {

// Decode the authored baseline preference before normal in-flow alignment
// would exchange first/last for a reversed baseline-sharing group.
GridAlign static_alignment(const GridTemplate& grid, const Element& child, bool columns) {
  const auto& p = child.grid_placement();
  auto value = columns ? p.justify_self : p.align_self;
  if (value == GridAlign::automatic) value = columns ? grid.justify_items : grid.align_items;
  const auto fallback = positioned_fallback(value);
  if (fallback == value) return alignment(grid, child, columns);
  return logical_alignment(fallback, grid, child, columns);
}

Rect static_grid_area(const GridElement& grid) {
  auto style = grid.style();
  style.padding = grid_detail::layout_insets(grid, style);
  return stack_box_content_rect(*grid.layout_bounds(), style);
}

} // namespace grid_detail

void GridElement::set_static_grid_item(bool enabled) { static_grid_item_ = enabled; }

std::optional<Point> GridElement::grid_static_position(const Element& child) const {
  const auto& p = grid_placement();
  if (!static_grid_item_ || !layout_bounds() || child.position() != Position::absolute ||
      child.grid_placement().external_containing_block || position() != Position::relative ||
      !tracks_.automatic_minimum || tracks_.containment.independent() || p.relative_container ||
      p.sticky || style().transform != AffineTransform::identity() || inline_style().transform)
    return {};
  const auto top = grid_detail::static_grid_area(*this).origin;
  const auto origin = layout_bounds()->origin;
  return Point{top.x - origin.x, top.y - origin.y};
}

namespace grid_detail {

// Grid §10.2: if both insets are auto, align in the static Grid's
// content box. Otherwise §10.1 uses the ancestor's resolved grid lines.
Point static_grid_origin(const GridElement& grid, const Element& child, Size size,
                         Point offset, Edges x, Edges y) {
  const auto& t = grid.grid_template();
  const bool horizontal = t.writing_mode == GridWritingMode::horizontal_tb;
  const auto [p, room] = static_grid_area(grid);
  const PositionedAxis ax{false, false, t.axis_reversed(horizontal), false, false, horizontal};
  const PositionedAxis ay{false, false, t.axis_reversed(!horizontal), false, false, !horizontal};
  return {offset.x + ax.position(static_alignment(t, child, horizontal), p.x - offset.x, room.width, size.width, x),
          offset.y + ay.position(static_alignment(t, child, !horizontal), p.y - offset.y, room.height, size.height, y)};
}

} // namespace grid_detail
} // namespace cgpui
