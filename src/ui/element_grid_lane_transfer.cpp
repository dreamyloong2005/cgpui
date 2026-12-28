#include "element_grid_lane_transfer_internal.hpp"
#include "element_grid_ratio_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::grid_detail {
namespace {
bool valid(GridAspectRatio ratio) {
  return ratio.width > 0 && ratio.height > 0 && std::isfinite(ratio.width) && std::isfinite(ratio.height);
}
} // namespace

bool measure_lane_ratio(const GridLaneBox& box, GridLaneItem& item, bool width, GridAspectRatio& ratio) {
  const auto& p = box.placement;
  const auto& s = p.limits;
  const auto m = box.min_content, n = box.max_content;
  const auto edges = box.replaced_edges.value_or(Size{});
  if (s.width || s.height || s.min_width || s.min_height || s.max_width || s.max_height ||
      s.width_floor != GridAreaMinimum::none || s.height_floor != GridAreaMinimum::none ||
      s.max_width_keyword != GridItemSizing::automatic || s.max_height_keyword != GridItemSizing::automatic ||
      s.width_keyword != GridItemSizing::automatic || s.height_keyword != GridItemSizing::automatic ||
      p.min_width_max_content || p.min_height_max_content || s.min_width_min_content ||
      s.min_height_min_content || m.width != n.width || m.height != n.height)
    return false;
  if (box.replaced_edges) {
    if (!(edges.width >= 0 && edges.height >= 0 && n.width > edges.width && n.height > edges.height))
      return false;
    ratio = {n.width - edges.width, n.height - edges.height};
    if (p.aspect_ratio && !p.aspect_ratio->prefer_natural) {
      ratio = *p.aspect_ratio;
      if (!valid(ratio)) return false;
      const float h = edges.height + (n.width - edges.width) * ratio.height / ratio.width;
      if (width) item.stacking_size = h;
      else item.min_content = item.max_content = h;
    }
    // The §6.6 maximum may cap the content minimum all the way to zero.
    // Preserve the edges without replacing the automatic minimum by a
    // specified minimum: an uncapped auto track must still fit the image.
    item.outer_floor = width ? edges.width : edges.height;
    if (item.minimum >= 0) item.minimum = std::max(item.minimum, item.outer_floor);
  } else {
    if (!p.aspect_ratio || n.width || n.height) return false;
    ratio = *p.aspect_ratio;
  }
  return valid(ratio);
}

Result<GridLaneLayout> resolve_lane_transfers(const GridTemplate& grid,
    std::span<GridLaneItem> items, GridLaneOptions options, bool width,
    std::span<const LaneRatioTransfer> transfers) {
  // Stretch uses the final area, not the intrinsic contribution. Remeasure
  // every changed item before packing again: a changed height can redirect
  // subsequent automatic items to tracks with different breadths.
  for (std::size_t pass = 0; pass <= transfers.size(); ++pass) {
    auto lanes = layout_grid_lanes(grid, items, options);
    if (!lanes) return lanes;
    bool changed = false;
    for (const auto& [index, ratio, edges] : transfers) {
      auto& item = items[index];
      const float breadth = std::max(item.outer_floor, lanes->areas[index].grid_size);
      LayoutConstraints limits;
      if (width) limits.min_size.width = limits.max_size.width = breadth;
      else limits.min_size.height = limits.max_size.height = breadth;
      EdgeSizes padding{};
      padding.left = edges.width;
      padding.top = edges.height;
      transfer_ratio(limits, {}, padding, ratio, {width, !width});
      const auto measured = width ? limits.min_size.height : limits.min_size.width;
      if (!std::isfinite(measured))
        return std::unexpected(Error{ErrorCode::invalid_argument, "nonfinite lane ratio size"});
      changed |= measured != item.stacking_size;
      item.stacking_size = measured;
    }
    if (!changed) return lanes;
  }
  return std::unexpected(Error{ErrorCode::invalid_argument, "unstable lane ratio placement"});
}

} // namespace cgpui::grid_detail
