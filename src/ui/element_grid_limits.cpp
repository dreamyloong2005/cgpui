#include "element_grid_limits_internal.hpp"
#include "element_grid_overflow_policy_internal.hpp"
#include "element_grid_ratio_internal.hpp"

#include "cgpui/ui/element_image_nodes.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cgpui::grid_detail {

const Style* limited_style(const Element& item, Size basis, std::optional<Style>& resolved) {
  const auto* e = unwrap(&item);
  const auto* s = box_style(e);
  const auto& sizes = item.grid_placement().limits;
  if (!s && e && (sizes.width || sizes.height)) s = &resolved.emplace();
  if (!s || (!sizes.min_width && !sizes.min_height && !sizes.max_width && !sizes.max_height))
    return s;
  auto& used = resolved ? *resolved : resolved.emplace(*s);
  const auto p = layout_insets(*e, *s);
  const auto& m = s->margin;
  const float x = m.left + p.left + m.right + p.right;
  const float y = m.top + p.top + m.bottom + p.bottom;
  // §5.2.1: evaluate a cyclic minimum with a zero basis, and
  // ignore a cyclic maximum for the max-content contribution.
  const auto apply = [](float& target, const std::optional<GridItemLimit>& size,
                        float area, float edges, bool max) {
    if (!size) return;
    const bool cyclic = size->has_percentage() && !std::isfinite(area);
    target = cyclic && max ? std::numeric_limits<float>::infinity()
                           : positive(size->resolve(cyclic ? 0 : area) + edges);
  };
  apply(used.min_size.width, sizes.min_width, basis.width, x, false);
  apply(used.min_size.height, sizes.min_height, basis.height, y, false);
  apply(used.max_size.width, sizes.max_width, basis.width, x, true);
  apply(used.max_size.height, sizes.max_height, basis.height, y, true);
  return &used;
}

void set_content_minimum(Contribution& c, const Element& element, bool width) {
  const auto* e = unwrap(&element);
  std::optional<Style> resolved;
  constexpr auto inf = std::numeric_limits<float>::infinity();
  const auto* s = limited_style(element, {inf, inf}, resolved);
  if (!s) return;
  const auto p = layout_insets(*e, *s);
  const auto& m = s->margin;
  c.outer_floor = positive(width ? p.left + p.right + m.left + m.right
                                 : p.top + p.bottom + m.top + m.bottom);
  const auto& placement = element.grid_placement();
  if (width ? placement.min_width_max_content : placement.min_height_max_content) {
    // Explicit minima do not receive the §6.6 automatic-minimum cap.
    c.min_content = c.minimum = c.max_content;
    return;
  }
  const float min = width ? s->min_size.width : s->min_size.height;
  // CSS Sizing §5.2.1: keep the opposite minimum when zeroing cyclic percentages.
  const auto& sizes = placement.limits;
  const auto& cap = width ? sizes.max_width : sizes.max_height;
  const auto& size = width ? sizes.width : sizes.height;
  const bool percentage = percentage_item_size(placement, *s, width);
  const auto* image = dynamic_cast<const ImageElement*>(e);
  // CSS Sizing 4 §4.2: a definite transfer also fixes the min-content contribution.
  if (width && !image && transfers_width(placement, *s)) c.min_content = c.max_content;
  const bool cyclic = image && (percentage || (cap && cap->has_percentage()));
  if (cyclic) {
    const auto [w, h] = image_ratio(*image, placement.aspect_ratio);
    const float other = width ? s->min_size.height - p.top - p.bottom - m.top - m.bottom
                              : s->min_size.width - p.left - p.right - m.left - m.right;
    const float floor = w > 0 && h > 0 ? positive(other * (width ? w / h : h / w)) : 0;
    float specified = percentage ? (size ? size->resolve(0) : 0) : cap->resolve(0);
    if (cap && cap->has_percentage()) specified = std::min(specified, cap->resolve(0));
    // §2.2: calc()'s absolute part can exceed the intrinsic maximum.
    // Floor max-content in that case; a cyclic cap alone cannot grow it.
    const float maximum = std::max(c.outer_floor, width ? s->max_size.width : s->max_size.height);
    c.min_content = std::min(percentage ? maximum : c.max_content,
                             c.outer_floor + std::max(floor, specified));
    c.max_content = std::max(c.max_content, c.min_content);
  }
  c.min_content = std::min(c.max_content, std::max(c.min_content, min));
  const auto keyword = width ? sizes.width_keyword : sizes.height_keyword;
  if (keyword == GridItemSizing::max_content) {
    c.minimum = c.min_content = c.max_content;
  } else if (keyword == GridItemSizing::fit_content || keyword == GridItemSizing::min_content) {
    // Grid §12.5: unlike stretch, these don't behave as auto or depend
    // on their containing block for the minimum contribution.
    c.minimum = c.min_content;
  } else if (preferred_item_size(placement, *s, width, inf)) {
    if (!cyclic) c.min_content = c.max_content;
    c.minimum = c.min_content;
  } else if (width ? sizes.min_width_min_content : sizes.min_height_min_content)
    c.minimum = c.min_content;
  else if ((width ? sizes.min_width : sizes.min_height) || min > 0 ||
             (width ? placement.zeros.min_width : placement.zeros.min_height) ||
             scrollable(element, s, width))
    c.minimum = std::max(min, c.outer_floor);
}

} // namespace cgpui::grid_detail
