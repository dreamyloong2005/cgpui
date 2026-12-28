#include "cgpui/ui/grid_subgrid_scroll.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cgpui {

Result<GridSubgridScroll> reserve_subgrid_scrollbars(
    const GridTemplate& grid, Style box, GridScrollbarOptions options,
    bool stable, bool overflow_x, bool overflow_y) {
  using Mode = GridOverflow;
  const auto valid = [](Mode m) { return m == Mode::automatic || m == Mode::scroll || m == Mode::hidden; };
  const auto bars = options.gutters;
  if (!valid(options.x) || !valid(options.y) || !std::isfinite(bars.width) ||
      !std::isfinite(bars.height) || bars.width < 0 || bars.height < 0 ||
      box.percentage_size.width || box.percentage_size.height)
    return std::unexpected(Error{ErrorCode::invalid_argument, "invalid or unresolved subgrid gutters"});
  const bool horizontal = options.x == Mode::scroll || (options.x == Mode::automatic && overflow_x);
  const bool vertical = options.y == Mode::scroll || (options.y == Mode::automatic && overflow_y);
  const bool h = grid.writing_mode == GridWritingMode::horizontal_tb;
  const float dx = vertical || (stable && h) ? bars.width : 0;
  const float dy = horizontal || (stable && !h) ? bars.height : 0;
  EdgeSizes reserved;
  (h && grid.used_rtl() ? reserved.left : reserved.right) = dx;
  (!h && grid.axis_reversed(true) ? reserved.top : reserved.bottom) = dy;
  // A definite content dimension includes scrollbar space. An intrinsic
  // axis instead adds this space to its outer contribution (Grid §9).
  auto& size = box.preferred_size;
  if ((size.width > 0 && size.width <= dx) || (size.height > 0 && size.height <= dy))
    return std::unexpected(Error{ErrorCode::invalid_argument, "subgrid gutter leaves no definite client"});
  if (size.width > 0) size.width -= dx;
  if (size.height > 0) size.height -= dy;
  box.padding.left += reserved.left;
  box.padding.top += reserved.top;
  box.padding.right += reserved.right;
  box.padding.bottom += reserved.bottom;
  box.overflow = Overflow::hidden;
  return GridSubgridScroll{std::move(box), reserved, horizontal, vertical};
}

} // namespace cgpui
