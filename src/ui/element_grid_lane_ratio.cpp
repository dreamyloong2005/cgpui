#include "cgpui/ui/grid_lane_ratio.hpp"

#include "element_grid_lanes_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui {

Result<GridLaneLayout> layout_grid_lane_ratio(const GridTemplate& grid,
    std::span<const GridLaneItem> items, GridLaneOptions options, GridAspectRatio ratio,
    float stacking_minimum, std::optional<float> stacking_maximum) {
  if (!(ratio.width > 0 && ratio.height > 0) || !std::isfinite(ratio.width) ||
      !std::isfinite(ratio.height) || !std::isfinite(stacking_minimum) || stacking_minimum < 0)
    return std::unexpected(Error{ErrorCode::invalid_argument, "invalid lane ratio or minimum"});
  const bool columns = grid_detail::lane_orientation(grid, options);
  const bool width = columns == (grid.writing_mode == GridWritingMode::horizontal_tb);
  const double scale = width ? double(ratio.width)/ratio.height : double(ratio.height)/ratio.width;
  const auto track = [&](float stack) { return static_cast<float>(stack * scale); };
  const auto stack = [&](float breadth) { return static_cast<float>(breadth / scale); };
  // Validate the original constraints before clamping or transferring them.
  for (float v : {options.minimum.value_or(0), options.stacking_extent.value_or(0),
                  stacking_maximum.value_or(0)})
    if (v < 0 || !std::isfinite(v))
      return std::unexpected(Error{ErrorCode::invalid_argument, "invalid lane ratio constraint"});
  const auto clamp_stack = [&](float size) {
    return std::max(stacking_minimum, std::min(size, stacking_maximum.value_or(size)));
  };
  if (options.stacking_extent) {
    options.stacking_extent = clamp_stack(*options.stacking_extent);
    if (options.intrinsic) {
      // CSS Sizing 4 §4.4: the dependent auto block size has a
      // content-based minimum, even after the inline maximum clamps
      // the size that transfers through the preferred ratio.
      if (!columns && !options.minimum && !grid.containment.contains_size(false)) {
        const auto natural = layout_grid_lanes(grid, items, options);
        if (!natural) return natural;
        options.minimum = natural->grid_size;
      }
      options.available = track(*options.stacking_extent);
      options.intrinsic = false;
    }
    return layout_grid_lanes(grid, items, options);
  }
  // CSS Sizing 4 §4.4: a transferred minimum participates in the
  // automatic repetition count, not just a final box-size clamp.
  if (options.intrinsic && columns) {
    options.minimum = std::max(options.minimum.value_or(0), track(stacking_minimum));
    if (stacking_maximum) {
      const auto bound = track(*stacking_maximum);
      options.maximum = std::min(options.maximum.value_or(bound), bound);
    }
  }
  auto probe = layout_grid_lanes(grid, items, options);
  if (!probe) return probe;
  if (options.intrinsic && !columns) {
    // For row lanes the automatic inline (stacking) size drives the
    // block size. Resolve the repeated rows again at that definite size.
    const float floor = std::max(stacking_minimum, stack(options.minimum.value_or(0)));
    options.stacking_extent = clamp_stack(std::max(floor, probe->stacking_size));
    if (options.maximum)
      options.stacking_extent = clamp_stack(std::max(floor, std::min(*options.stacking_extent, stack(*options.maximum))));
    options.available = track(*options.stacking_extent);
    options.intrinsic = false;
  } else {
    options.stacking_extent = clamp_stack(stack(probe->grid_size));
  }
  return layout_grid_lanes(grid, items, options);
}

} // namespace cgpui
