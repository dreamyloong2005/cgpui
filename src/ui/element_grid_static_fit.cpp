#include "element_grid_static_area_internal.hpp"

#include "cgpui/ui/grid_template.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::grid_detail {
namespace {

// Position §3.5.1: the static edge fixes the stronger inset. A center
// alignment uses the largest symmetric fit about the static center.
// Do not apply overflow safety until the margin box has been measured.
float fit(GridAlign align, bool reverse, float start, float extent, float available) {
  using A = GridAlign;
  if (align == A::center || align == A::safe_center) {
    const float center = start + extent / 2;
    return 2 * std::min(std::abs(center), std::abs(available - center));
  }
  const bool end = align == A::end || align == A::safe_end;
  return std::max(0.F, end != reverse ? start + extent : available - start);
}

} // namespace

// The containing block is also the percentage basis. Restrict only
// the available space for automatic sizes, not that percentage basis.
void fit_static_grid(Size& room, const GridTemplate& grid, GridEdgeFlags insets,
                     GridAlign x, GridAlign y, Rect area, Rect block) {
  const bool horizontal = grid.writing_mode == GridWritingMode::horizontal_tb;
  if (!insets.left && !insets.right) {
    const bool reverse = grid.axis_reversed(horizontal);
    room.width = fit(x, reverse, area.origin.x - block.origin.x, area.size.width, block.size.width);
  }
  if (!insets.top && !insets.bottom)
    room.height = fit(y, grid.axis_reversed(!horizontal), area.origin.y - block.origin.y,
                      area.size.height, block.size.height);
}

} // namespace cgpui::grid_detail
