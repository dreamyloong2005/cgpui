#include "cgpui/ui/grid_lane_image.hpp"

#include "element_grid_lanes_internal.hpp"
#include "element_grid_ratio_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui {
namespace {

bool responsive_image(const GridPlacement& p, bool width) {
  const auto& s = p.limits;
  const auto& axis = width ? s.width : s.height;
  const auto keyword = width ? s.width_keyword : s.height_keyword;
  const auto& cap = width ? s.max_width : s.max_height;
  const bool stretch = keyword == GridItemSizing::stretch && !axis;
  const bool percent = keyword == GridItemSizing::automatic && axis && (axis->calculation ||
      (axis->percent && std::isfinite(*axis->percent) && *axis->percent >= 0 && axis->pixels == 0));
  const auto has = [](const GridEdgeSizes& e) { return e.top || e.right || e.bottom || e.left; };
  return s.width_floor == GridAreaMinimum::none && s.height_floor == GridAreaMinimum::none &&
         (stretch || percent) && !(width ? s.height : s.width) &&
         s.max_width_keyword == GridItemSizing::automatic && s.max_height_keyword == GridItemSizing::automatic &&
         (!cap || (!cap->has_percentage() && std::isfinite(cap->pixels) && cap->pixels >= 0)) &&
         !s.min_width && !s.min_height && !(width ? s.max_height : s.max_width) &&
         !p.min_width_max_content && !p.min_height_max_content && !has(p.margin) &&
         !has(p.padding) && !s.min_width_min_content && !s.min_height_min_content &&
         (width ? s.height_keyword : s.width_keyword) == GridItemSizing::automatic;
}

float capped(const GridPlacement& p, bool width, float size) {
  const auto& limit = width ? p.limits.max_width : p.limits.max_height;
  return limit ? std::min(size, limit->pixels) : size;
}

Size transferred(const GridPlacement& p, Size ratio, bool width, float basis) {
  const auto& size = width ? p.limits.width : p.limits.height;
  const float length = capped(p, width, size ? size->resolve(basis) : basis);
  LayoutConstraints limits;
  grid_detail::constrain_image(limits, ratio, {}, width ? std::optional(length) : std::nullopt,
                               width ? std::nullopt : std::optional(length));
  return limits.min_size;
}

} // namespace

Result<GridLaneBoxLayout> layout_grid_lane_images(
    const GridTemplate& grid, std::span<const GridLaneImage> images, GridLaneOptions options) {
  const bool columns = grid_detail::lane_orientation(grid, options);
  const bool width = columns == (grid.writing_mode == GridWritingMode::horizontal_tb);
  std::vector<GridLaneItem> items;
  items.reserve(images.size());
  GridLaneBoxLayout result;
  result.sizes.resize(images.size());
  for (const auto& [p, asset] : images) {
    const auto [w, h] = grid_detail::image_dimensions(asset, p.aspect_ratio);
    const bool stack = (width ? p.limits.height : p.limits.width).has_value();
    if (!responsive_image(p, stack ? !width : width) || (stack && !options.stacking_extent) ||
        !(w > 0 && h > 0) || !std::isfinite(w) || !std::isfinite(h))
      return std::unexpected(Error{ErrorCode::invalid_argument, "unsupported lane image size"});
    if (stack) {
      // A definite stacking axis is independent of lane breadth. Resolve
      // the percentage now, before the intrinsic and auto-repeat probes.
      const auto used = transferred(p, {w, h}, !width, *options.stacking_extent);
      result.sizes[items.size()] = used;
      const float track = width ? used.width : used.height;
      items.push_back({p, track, track, track, width ? used.height : used.width});
      continue;
    }
    // CSS Sizing §5.2.1: a cyclic percentage on a compressible image
    // computes against zero for min-content, but as auto for max-content.
    const auto& size = width ? p.limits.width : p.limits.height;
    const float max = capped(p, width, width ? w : h);
    const float min = size ? capped(p, width, size->resolve(0)) : max;
    items.push_back({p, min, std::max(min, max), min, width ? h : w});
  }
  // Unequal tracks can change an image's placement and therefore the
  // size that later items see. Every pass fixes at least the next item
  // in order-modified sequence; never return stale stacking offsets.
  for (std::size_t pass = 0; pass <= images.size(); ++pass) {
    auto lanes = layout_grid_lanes(grid, items, options);
    if (!lanes) return std::unexpected(lanes.error());
    bool changed = false;
    for (std::size_t i = 0; i < images.size(); ++i) {
      const auto& [p, asset] = images[i];
      if (width ? p.limits.height : p.limits.width) continue;
      const auto measured = transferred(p, grid_detail::image_dimensions(asset, p.aspect_ratio),
                                        width, lanes->areas[i].grid_size);
      if (!std::isfinite(measured.width) || !std::isfinite(measured.height))
        return std::unexpected(Error{ErrorCode::invalid_argument, "nonfinite lane image size"});
      result.sizes[i] = measured;
      const float stack = width ? measured.height : measured.width;
      changed |= stack != items[i].stacking_size;
      items[i].stacking_size = stack;
    }
    if (!changed) {
      result.lanes = std::move(*lanes);
      return result;
    }
  }
  return std::unexpected(Error{ErrorCode::invalid_argument, "unstable lane image placement"});
}

} // namespace cgpui
