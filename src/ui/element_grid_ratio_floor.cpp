#include "element_grid_ratio_internal.hpp"
#include "element_grid_limits_internal.hpp"
#include "element_grid_overflow_policy_internal.hpp"
#include "cgpui/ui/element_image_nodes.hpp"

#include <cmath>

namespace cgpui::grid_detail {

// Sizing 4 §4.3: a definite preferred size transfers through the
// ratio, but cannot suppress the opposite content-based minimum.
// The intrinsic probe measures just that axis, leaving the other
// size definite so wrapping and nested track layout see it.
RatioAxes ratio_floors(const Element& item, RatioAxes fixed, Size basis, bool horizontal) {
  const auto& p = item.grid_placement();
  if (!p.aspect_ratio || !(p.aspect_ratio->width > 0 && p.aspect_ratio->height > 0)) return {};
  const auto* e = unwrap(&item);
  const auto* s = box_style(e);
  if (!s || dynamic_cast<const ImageElement*>(e)) return {};
  const auto& limits = p.limits;
  // A percentage driver needs a definite basis. A cyclic percentage
  // must not be treated as an authored size during intrinsic layout.
  const bool x = (fixed.width && std::isfinite(basis.width)) || preferred_item_size(p, *s, true, basis.width);
  const bool y = (fixed.height && std::isfinite(basis.height)) || preferred_item_size(p, *s, false, basis.height);
  // Grid §12.1, Sizing §5.2.1: a cyclic inline percentage is auto
  // for the column contribution, including its content minimum. A
  // resolved percentage already supplies x or y above.
  if (!x && y && limits.width_keyword == GridItemSizing::automatic &&
      (horizontal || !percentage_item_size(p, *s, true)) &&
      !p.min_width_max_content && !p.zeros.min_width && !limits.min_width && !s->min_size.width &&
      !limits.min_width_min_content && limits.width_floor == GridAreaMinimum::none &&
      !scrollable(item, s, true)) return {true, false};
  if (x && !y && limits.height_keyword == GridItemSizing::automatic &&
      (!horizontal || !percentage_item_size(p, *s, false)) &&
      !p.min_height_max_content && !p.zeros.min_height && !limits.min_height && !s->min_size.height &&
      !limits.min_height_min_content && limits.height_floor == GridAreaMinimum::none &&
      !scrollable(item, s, false)) return {false, true};
  return {};
}

} // namespace cgpui::grid_detail
