#include "cgpui/ui/grid_lane_containment.hpp"

#include "element_grid_lanes_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui {

Result<GridLaneLayout> layout_size_contained_grid_lanes(const GridTemplate& grid,
    std::span<const GridLaneItem> items, GridLaneOptions options, GridLaneContainment containment) {
  const auto [w, h, control] = containment;
  for (float n : {w.value_or(0), h.value_or(0), control.width, control.height}) {
    if (!std::isfinite(n) || n < 0)
      return std::unexpected(Error{ErrorCode::invalid_argument, "invalid intrinsic inner size"});
  }
  const bool columns = grid_detail::lane_orientation(grid, options);
  const bool width = columns == (grid.writing_mode == GridWritingMode::horizontal_tb);
  const bool inline_only = grid.containment.contains_size(true) && !grid.containment.contains_size(false);
  if (!options.stacking_extent && !(inline_only && columns))
    options.stacking_extent = width ? h.value_or(control.height) : w.value_or(control.width);
  if (options.intrinsic && !(inline_only && !columns)) {
    if (const auto size = width ? w : h) {
      options.available = *size;
    } else {
      // Fixed tracks still contribute when there are no items. Conversely,
      // an explicit inner size replaces their total, not a child's measure.
      const auto empty = layout_grid_lanes(grid, {}, options);
      if (!empty) return std::unexpected(empty.error());
      options.available = std::max(empty->grid_size, width ? control.width : control.height);
    }
    options.intrinsic = false;
  }
  return layout_grid_lanes(grid, items, options);
}

} // namespace cgpui
