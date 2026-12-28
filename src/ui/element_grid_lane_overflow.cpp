#include "element_grid_lane_overflow_internal.hpp"
#include "element_grid_lanes_internal.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"

#include <algorithm>

namespace cgpui {
namespace grid_detail {

// Scrollable overflow follows the two traversal directions. Neither
// reversal changes writing mode, placement line indices or gutter side.
ScrollOrigin lane_origin(const GridTemplate& grid, bool width, bool track, bool fill) {
  const bool horizontal = grid.writing_mode == GridWritingMode::horizontal_tb;
  const bool right = grid.axis_reversed(horizontal);
  return {right != (width ? track : fill), grid.axis_reversed(!horizontal) != (width ? fill : track)};
}

ScrollOrigin scroll_origin(const GridTemplate& grid) {
  GridLaneOptions options;
  if (grid.lanes && grid.lanes->display != GridLaneDisplay::unspecified)
    lane_orientation(grid, options);
  const bool width = options.columns == (grid.writing_mode == GridWritingMode::horizontal_tb);
  return lane_origin(grid, width, options.track_reverse, options.fill_reverse);
}

void fit_lane_tracks(Axis& axis, float size, const GridLaneOptions& options) {
  axis.fit(size);
  // Only a scroll container starts at the far edge of overflowing
  // reversed tracks. With visible overflow, or when the tracks fit, only
  // traversal reverses. An oversized item alone must not move tracks.
  if (!options.track_reverse || options.host != GridLayoutHost::scrollport ||
      axis.inherited || axis.sizes.empty() || axis.distribution != GridDistribution::stretch) return;
  const auto end = axis.offsets.back() + axis.sizes.back();
  if (static_cast<float>(end) > size)
    for (auto& offset : axis.offsets) offset += size - end;
}

} // namespace grid_detail

Size grid_lane_scroll_size(const GridTemplate& grid, const GridLaneLayout& layout,
    EdgeSizes pad, std::span<const Rect> margins, std::span<const Rect> extra) {
  const bool width = layout.columns == (grid.writing_mode == GridWritingMode::horizontal_tb);
  const auto [rx, ry] = grid_detail::lane_origin(grid, width, layout.track_reverse, layout.fill_reverse);
  const auto& t = layout.tracks;
  float grid_end = layout.grid_size;
  for (std::size_t i = 0; i < std::min(t.offsets.size(), t.sizes.size()); ++i)
    grid_end = std::max(grid_end, layout.track_reverse ? layout.grid_size - t.offsets[i]
                                                      : t.offsets[i] + t.sizes[i]);
  const auto stack_end = std::max(layout.stacking_extent, layout.fill_reverse
      ? layout.stacking_extent - layout.stacking_start : layout.stacking_start + layout.stacking_size);
  const auto w = width ? layout.grid_size : layout.stacking_extent;
  const auto h = width ? layout.stacking_extent : layout.grid_size;
  const float x = rx ? pad.right : pad.left, y = ry ? pad.bottom : pad.top;
  Size result{(width ? grid_end : stack_end) + pad.left + pad.right,
              (width ? stack_end : grid_end) + pad.top + pad.bottom};
  const auto include = [&](Rect r, bool flow) {
    const float right = rx ? w - r.origin.x : r.origin.x + r.size.width;
    const float bottom = ry ? h - r.origin.y : r.origin.y + r.size.height;
    result.width = std::max(result.width, right + (flow ? pad.left + pad.right : x));
    result.height = std::max(result.height, bottom + (flow ? pad.top + pad.bottom : y));
  };
  for (const auto& box : margins) include(box, true);
  for (const auto& box : extra) include(box, false);
  return result;
}

} // namespace cgpui
