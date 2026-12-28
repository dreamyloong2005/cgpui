#include "element_grid_lane_absolute_internal.hpp"

#include "element_grid_limits_internal.hpp"
#include "element_grid_ratio_internal.hpp"
#include "element_grid_static_area_internal.hpp"

#include <cmath>

namespace cgpui {
namespace {
using namespace grid_detail;

// Explicit start/end follow writing direction. Only the default static
// position and flow-relative keywords follow the traversal reversal.
GridAlign lane_align(const GridTemplate& grid, const GridLaneLayout& lanes, const GridPlacement& p,
                     bool columns, bool automatic) {
  auto value = columns ? p.justify_self : p.align_self;
  if (automatic && value == GridAlign::automatic) value = columns ? grid.justify_items : grid.align_items;
  if (value == GridAlign::safe_normal) value = GridAlign::normal;
  value = positioned_fallback(value);
  const bool reverse = lanes.columns == columns ? lanes.track_reverse : lanes.fill_reverse;
  if (automatic && reverse && (value == GridAlign::automatic || value == GridAlign::normal))
    return GridAlign::end;
  return logical_alignment(value, grid, p, columns, reverse);
}

bool valid(float size) { return std::isfinite(size) && size >= 0; }
bool finite(Point p) { return std::isfinite(p.x) && std::isfinite(p.y); }
} // namespace

Result<Rect> place_grid_lane_absolute(const GridTemplate& grid, const GridLaneLayout& lanes,
    Element& item, EdgeSizes padding, Point offset, std::optional<Point> anchor) {
  return grid_detail::place_lane_absolute(grid, lanes, item, padding, offset, anchor, {});
}

Result<Rect> grid_detail::place_lane_absolute(const GridTemplate& grid, const GridLaneLayout& lanes,
    Element& item, EdgeSizes padding, Point offset, std::optional<Point> anchor, const LayoutInput& parent) {
  using namespace grid_detail;
  const auto& p = item.grid_placement();
  if (item.position() == Position::relative ||
      (item.position() == Position::fixed && !p.external_containing_block) ||
      !valid(lanes.grid_size) || !valid(lanes.stacking_extent) ||
      !valid(padding.left) || !valid(padding.right) || !valid(padding.top) || !valid(padding.bottom) ||
      !finite(offset) || (anchor && !finite(*anchor)))
    return std::unexpected(Error{ErrorCode::invalid_argument, "invalid out-of-flow lane item"});
  const bool horizontal = grid.writing_mode == GridWritingMode::horizontal_tb;
  const bool width = horizontal == lanes.columns;
  const Size content = width ? Size{lanes.grid_size, lanes.stacking_extent}
                             : Size{lanes.stacking_extent, lanes.grid_size};
  Rect limit{{offset.x - padding.left, offset.y - padding.top},
             {content.width + padding.left + padding.right, content.height + padding.top + padding.bottom}};
  Rect block;
  if (p.external_containing_block) {
    block = limit = *p.external_containing_block;
  } else {
    auto result = grid_lane_containing_block(grid, lanes, p, padding);
    if (!result) return std::unexpected(std::move(result.error()));
    block = *result;
    block.origin.x += offset.x;
    block.origin.y += offset.y;
  }
  if (!valid(block.size.width) || !valid(block.size.height) || !finite(block.origin))
    return std::unexpected(Error{ErrorCode::invalid_argument, "invalid lane containing block"});
  Layout::resolve_item_edges(item, horizontal ? block.size.width : block.size.height, true);
  const auto [inset, flags] = positioned_insets(item, block.size);
  const auto [l, r, t, b] = flags;
  const auto x = lane_align(grid, lanes, p, horizontal, !l && !r);
  const auto y = lane_align(grid, lanes, p, !horizontal, !t && !b);
  const Size room{block.size.width - inset.left - inset.right, block.size.height - inset.top - inset.bottom};
  if (!std::isfinite(room.width) || !std::isfinite(room.height))
    return std::unexpected(Error{ErrorCode::invalid_argument, "nonfinite lane inset"});
  LayoutInput input{.grid_observer = parent.grid_observer, .flex_observer = parent.flex_observer};
  auto& c = input.constraints;
  c.max_size = {positive(room.width), positive(room.height)};
  if (p.external_containing_block && !anchor)
    fit_static_grid(c.max_size, grid, flags, x, y, {offset, content}, block);
  if (l && r && stretches(x, &item, true)) c.min_size.width = c.max_size.width;
  if (t && b && stretches(y, &item, false)) c.min_size.height = c.max_size.height;
  auto keywords = LayoutConstraints{};
  if (needs_item_keywords(p))
    keywords = Layout::item_keywords(input, item, grid, c.max_size, block.size, {}, nullptr);
  constrain_css_item(c, item, block.size, keywords);
  const auto size = item.layout(input).size;
  const auto& m = p.auto_margins;
  const bool rx = grid.axis_reversed(horizontal);
  const PositionedAxis ax{l, r, rx, m.left, m.right, horizontal};
  const PositionedAxis ay{t, b, grid.axis_reversed(!horizontal), m.top, m.bottom, !horizontal};
  // An outside containing block supplies the percentage basis, but not
  // the static-position rectangle when both physical insets are auto.
  const bool ex = p.external_containing_block && !l && !r;
  const bool ey = p.external_containing_block && !t && !b;
  const float left = ax.position(x, ex ? offset.x : block.origin.x + inset.left,
      ex ? content.width : room.width, size.width, {limit.origin.x, limit.origin.x + limit.size.width},
      horizontal ? p.unsafe_justify_self : p.unsafe_align_self);
  const float top = ay.position(y, ey ? offset.y : block.origin.y + inset.top,
      ey ? content.height : room.height, size.height, {limit.origin.y, limit.origin.y + limit.size.height},
      horizontal ? p.unsafe_align_self : p.unsafe_justify_self);
  const Rect box{{anchor && !l && !r ? anchor->x : left, anchor && !t && !b ? anchor->y : top}, size};
  if (!finite(box.origin) || !valid(size.width) || !valid(size.height))
    return std::unexpected(Error{ErrorCode::invalid_argument, "invalid positioned lane box"});
  item.place_layout(box);
  return box;
}
} // namespace cgpui
