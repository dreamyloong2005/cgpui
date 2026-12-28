#include "cgpui/ui/grid_lane_scrollport.hpp"

#include "cgpui/ui/grid_lane_geometry.hpp"
#include "element_grid_lanes_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui {

Result<GridLaneScrollport> layout_grid_lane_scrollport(
    const GridTemplate& grid, std::span<const GridLaneItem> items, std::span<const Size> outer,
    Size content, EdgeSizes padding, Size gutters) {
  const auto invalid = [](const char* reason) {
    return std::unexpected(Error{ErrorCode::invalid_argument, reason});
  };
  if (outer.size() != items.size()) return invalid("missing or extra grid-lanes outer sizes");
  for (float size : {content.width, content.height, padding.top, padding.right, padding.bottom,
                     padding.left, gutters.width, gutters.height})
    if (!std::isfinite(size) || size < 0) return invalid("invalid grid-lanes scrollport dimension");

  GridLaneOptions options;
  options.host = GridLayoutHost::scrollport;
  const bool columns = grid_detail::lane_orientation(grid, options);
  const bool width = columns == (grid.writing_mode == GridWritingMode::horizontal_tb);
  for (std::size_t i = 0; i < items.size(); ++i) {
    const auto& p = items[i].placement;
    const float stack = width ? outer[i].height : outer[i].width;
    if (items[i].stacking_maximum || items[i].stacking_size != stack || p.sticky ||
        p.external_containing_block)
      return invalid("expected fixed in-flow grid-lanes margin boxes");
  }

  // CSS Overflow §4: start without auto scrollbars. Each reservation
  // reduces the opposite axis and may change track count, packing, or
  // relative offsets. Add each gutter at most once per layout.
  GridLaneScrollport result;
  result.boxes.reserve(items.size());
  Size room = content;
  for (;;) {
    options.available = width ? room.width : room.height;
    options.stacking_extent = width ? room.height : room.width;
    auto lanes = layout_grid_lanes(grid, items, options);
    if (!lanes) return std::unexpected(std::move(lanes.error()));
    result.lanes = std::move(*lanes);
    result.boxes.clear();
    for (std::size_t i = 0; i < items.size(); ++i) {
      auto box = grid_lane_margin_box(grid, result.lanes, i, items[i].placement, outer[i]);
      if (!box) return std::unexpected(std::move(box.error()));
      if (!std::isfinite(box->origin.x) || !std::isfinite(box->origin.y))
        return invalid("nonfinite grid-lanes scrollport item origin");
      result.boxes.push_back(*box);
    }
    // Every in-flow edge receives the same padding. Compare reach before
    // adding it: (w + left) + right can differ from w + (left + right)
    // by an ulp and spuriously reserve an entire scrollbar.
    const auto reach = grid_lane_scroll_size(grid, result.lanes, {}, result.boxes);
    result.client = {room.width + padding.left + padding.right,
                     room.height + padding.top + padding.bottom};
    result.scroll = {reach.width + padding.left + padding.right,
                     reach.height + padding.top + padding.bottom};
    if (!std::isfinite(result.scroll.width) || !std::isfinite(result.scroll.height))
      return invalid("nonfinite grid-lanes scroll extent");
    const Size before = room;
    if (reach.height > before.height)
      room.width = std::max(0.F, content.width - gutters.width);
    if (reach.width > before.width)
      room.height = std::max(0.F, content.height - gutters.height);
    if (room.width == before.width && room.height == before.height) return result;
  }
}

} // namespace cgpui
