#include "element_grid_ratio_internal.hpp"
#include "element_grid_limits_internal.hpp"
#include "element_grid_descendant_image_internal.hpp"

#include "cgpui/ui/element_image_nodes.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cgpui::grid_detail {

GridAlign ratio_alignment(const GridTemplate& t, const Element& item, bool columns) {
  const auto& p = item.grid_placement();
  if (!p.aspect_ratio || p.aspect_ratio->width <= 0 || p.aspect_ratio->height <= 0)
    return GridAlign::normal;
  // Only an independent block size can drive the inline size. A cyclic
  // percentage behaves as auto during intrinsic track sizing.
  if (!columns) return GridAlign::start;
  const auto other = p.align_self == GridAlign::automatic ? t.align_items : p.align_self;
  const bool horizontal = t.writing_mode == GridWritingMode::horizontal_tb;
  const auto* s = box_style(unwrap(&item));
  if (other == GridAlign::stretch ||
      (s && preferred_item_size(p, *s, !horizontal, std::numeric_limits<float>::infinity())))
    return GridAlign::start;
  return GridAlign::normal;
}

bool depends_on_ratio(const Element& item) {
  if (has_ratio(item)) return true;
  const auto* grid = dynamic_cast<const GridElement*>(unwrap(&item));
  if (!grid) return false;
  const auto& t = grid->grid_template();
  if (!t.shares_axis(t.writing_mode == GridWritingMode::horizontal_tb))
    return false;
  return std::ranges::any_of(grid->children(), [](const auto& child) {
    return child && child->position() == Position::relative && depends_on_ratio(*child);
  });
}

// Grid §12.1: transfer a definite shared row to the standalone columns.
// Vertical writing makes this a width probe, not a height probe. Do not
// apply this intrinsic-sizing rule to final aspect-ratio alignment.
GridAlign probe_alignment(const GridTemplate& t, const Element& item, bool columns, bool inherited_rows) {
  const auto own = item.grid_placement().align_self;
  if (!columns && inherited_rows && !t.shares_axis(true) && has_ratio(item))
    return own == GridAlign::automatic ? t.align_items : own;
  return alignment(t, item, columns);
}

bool ratio_probe(LayoutConstraints& limits, const GridTemplate& t, const Element& item,
                 float height) {
  if (!has_ratio(item)) return false;
  const bool horizontal = t.writing_mode == GridWritingMode::horizontal_tb;
  const auto& p = item.grid_placement();
  const auto y = probe_alignment(t, item, !horizontal, t.shares_axis(false));
  const auto* s = box_style(unwrap(&item));
  if (s && percentage_item_size(p, *s, false)) limits.max_size.height = height;
  else if (stretches(y, &item, false)) {
    limits.min_size.height = limits.max_size.height = height;
    return true;
  } else if ((p.limits.min_height && p.limits.min_height->has_percentage()) ||
             (p.limits.max_height && p.limits.max_height->has_percentage())) {
    limits.max_size.height = height;
  }
  return false;
}

Size image_dimensions(const ImageAssetDescriptor& asset, std::optional<GridAspectRatio> ratio) {
  float w = asset.logical_size.width > 0 ? asset.logical_size.width : asset.pixel_width;
  float h = asset.logical_size.height > 0 ? asset.logical_size.height : asset.pixel_height;
  if (ratio && ratio->width > 0 && ratio->height > 0 &&
      (!ratio->prefer_natural || w <= 0 || h <= 0)) {
    if (w > 0) h = w * ratio->height / ratio->width;
    else if (h > 0) w = h * ratio->width / ratio->height;
  }
  return {w, h};
}

} // namespace cgpui::grid_detail
