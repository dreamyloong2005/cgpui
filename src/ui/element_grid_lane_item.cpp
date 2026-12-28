#include "cgpui/ui/grid_lane_item.hpp"

#include "element_grid_lanes_internal.hpp"
#include "element_grid_lane_transfer_internal.hpp"
#include "element_grid_limits_internal.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cgpui {
namespace {

using Limit = std::optional<GridItemLimit>;
using Sizing = GridItemSizing;

struct AxisBox {
  float low, high;
  const Limit &preferred, &minimum, &maximum;
  bool max_content_minimum, min_content_minimum;
  Sizing keyword, maximum_keyword;
  GridAreaMinimum floor;

  bool valid() const {
    if (!std::isfinite(low) || !std::isfinite(high) || low < 0 || low > high) return false;
    if (minimum.has_value() + max_content_minimum + min_content_minimum +
            (floor != GridAreaMinimum::none) > 1 ||
        (preferred && keyword != Sizing::automatic) ||
        (maximum && maximum_keyword != Sizing::automatic)) return false;
    for (auto* v : {&preferred, &minimum, &maximum}) {
      if (*v && !(*v)->calculation &&
          (!std::isfinite((*v)->pixels) || !std::isfinite((*v)->percent.value_or(0)))) return false;
    }
    return true;
  }

  // When the percentage basis is indefinite, the whole preferred or
  // maximum size becomes auto/none, including the absolute part of calc().
  // A cyclic minimum instead substitutes zero for the percentage basis.
  static float value(const Limit& limit, std::optional<float> basis, float fallback) {
    if (!limit || (!basis && limit->has_percentage())) return fallback;
    return limit->resolve(basis.value_or(0));
  }

  float resolve(std::optional<float> basis, float natural, bool maximum_probe = false) const {
    const auto room = basis.value_or(std::numeric_limits<float>::infinity());
    const auto area_floor = grid_detail::area_minimum(floor, room, maximum_probe ? high : low, high);
    const auto lower = max_content_minimum ? high :
                       min_content_minimum ? low : value(minimum, basis.value_or(0), area_floor);
    if (keyword == Sizing::min_content) natural = low;
    if (keyword == Sizing::max_content) natural = high;
    const auto cap = value(maximum, basis, grid_detail::keyword_maximum(
        maximum_keyword, basis.value_or(std::numeric_limits<float>::infinity()), low, high));
    return std::max(lower, std::min(cap, value(preferred, basis, natural)));
  }

  float contribution() const {
    if ((preferred && !preferred->has_percentage()) || keyword == Sizing::max_content ||
        keyword == Sizing::min_content) return resolve({}, low);
    if (floor == GridAreaMinimum::fit_content) return low;
    if (floor == GridAreaMinimum::stretch) return 0;
    if (max_content_minimum) return high;
    if (min_content_minimum) return low;
    return minimum ? value(minimum, 0, 0) : -1.F;
  }

  float used(std::optional<float> basis, bool stretch, bool inline_axis) const {
    float natural = high;
    if (basis && (keyword == Sizing::stretch || (stretch && keyword == Sizing::automatic)))
      natural = *basis;
    else if (basis && (inline_axis || keyword == Sizing::fit_content))
      natural = std::clamp(*basis, low, high);
    return resolve(basis, natural);
  }
};

AxisBox dimensions(const GridLaneBox& box, bool width) {
  const auto& s = box.placement.limits;
  return width ? AxisBox{box.min_content.width, box.max_content.width, s.width, s.min_width,
                         s.max_width, box.placement.min_width_max_content, s.min_width_min_content,
                         s.width_keyword, s.max_width_keyword, s.width_floor}
               : AxisBox{box.min_content.height, box.max_content.height, s.height, s.min_height,
                         s.max_height, box.placement.min_height_max_content, s.min_height_min_content,
                         s.height_keyword, s.max_height_keyword, s.height_floor};
}

bool decorated(const GridPlacement& p) {
  const auto has = [](const GridEdgeSizes& s) { return s.left || s.right || s.top || s.bottom; };
  return has(p.margin) || has(p.padding);
}

bool stretches(const GridTemplate& grid, const GridLaneBox& box, bool columns, bool width) {
  const auto& p = box.placement;
  auto align = columns ? p.justify_self : p.align_self;
  if (align == GridAlign::automatic) align = columns ? grid.justify_items : grid.align_items;
  const auto& m = p.auto_margins;
  if (width ? m.left || m.right : m.top || m.bottom) return false;
  if (align != GridAlign::normal && align != GridAlign::safe_normal) return align == GridAlign::stretch;
  return !box.replaced_edges && (!p.aspect_ratio || columns);
}

} // namespace

Result<GridLaneBoxLayout> layout_grid_lane_boxes(
    const GridTemplate& grid, std::span<const GridLaneBox> boxes, GridLaneOptions options) {
  const bool columns = grid_detail::lane_orientation(grid, options);
  const bool width = columns == (grid.writing_mode == GridWritingMode::horizontal_tb);
  std::vector<GridLaneItem> items;
  std::vector<grid_detail::LaneRatioTransfer> transfers;
  items.reserve(boxes.size());
  for (const auto& box : boxes) {
    const auto axis = dimensions(box, width);
    const auto cross = dimensions(box, !width);
    const auto& p = box.placement;
    if (!axis.valid() || !cross.valid() || decorated(p))
      return std::unexpected(Error{ErrorCode::invalid_argument, "invalid or decorated lane box"});
    const bool horizontal = p.writing_mode.value_or(grid.writing_mode) == GridWritingMode::horizontal_tb;
    const auto scrollable = width ? p.scrollable_x : p.scrollable_y;
    float minimum = axis.contribution();
    if (minimum < 0 && scrollable.value_or(p.overflow && p.overflow->scrollable())) minimum = 0;
    items.push_back({p, axis.resolve({}, axis.low), axis.resolve({}, axis.high, true), minimum,
                     cross.used(options.stacking_extent, false, horizontal != width)});
    if (!cross.preferred && cross.keyword == Sizing::automatic)
      items.back().stacking_maximum = cross.resolve(options.stacking_extent,
                                                    std::numeric_limits<float>::max());
    if (box.replaced_edges || p.aspect_ratio) {
      GridAspectRatio ratio;
      if (!grid_detail::measure_lane_ratio(box, items.back(), width, ratio))
        return std::unexpected(Error{ErrorCode::invalid_argument, "unsupported lane ratio sizing"});
      if (stretches(grid, box, columns, width))
        transfers.push_back({items.size()-1, ratio, box.replaced_edges.value_or(Size{})});
    }
  }
  auto lanes = grid_detail::resolve_lane_transfers(grid, items, options, width, transfers);
  if (!lanes) return std::unexpected(std::move(lanes.error()));
  GridLaneBoxLayout result{std::move(*lanes)};
  result.sizes.reserve(items.size());
  for (std::size_t i = 0; i < items.size(); ++i) {
    const auto& p = items[i].placement;
    const bool stretch = stretches(grid, boxes[i], columns, width);
    const bool horizontal = p.writing_mode.value_or(grid.writing_mode) == GridWritingMode::horizontal_tb;
    const float available = result.lanes.areas[i].grid_size;
    const float used = (boxes[i].replaced_edges || p.aspect_ratio)
        ? (stretch ? std::max(available, items[i].outer_floor) : items[i].max_content)
        : dimensions(boxes[i], width).used(available, stretch, horizontal == width);
    const float stack = result.lanes.areas[i].stacking_size;
    if (!std::isfinite(used))
      return std::unexpected(Error{ErrorCode::invalid_argument, "nonfinite lane item size"});
    result.sizes.push_back(width ? Size{used, stack} : Size{stack, used});
  }
  return result;
}

} // namespace cgpui
