#include "element_flex_css_internal.hpp"
#include "element_grid_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::flex_detail {

float extent(Size size, Axis a) { return a.horizontal ? size.width : size.height; }

Size physical(Axis a, float main, float cross) {
  return a.horizontal ? Size{main, cross} : Size{cross, main};
}

Sides sides(EdgeSizes e, Axis a, GridAutoMargins automatic) {
  Sides m = a.horizontal ? Sides{e.left, e.right, automatic.left, automatic.right}
                         : Sides{e.top, e.bottom, automatic.top, automatic.bottom};
  if (a.reversed) {
    std::swap(m.before, m.after);
    std::swap(m.auto_before, m.auto_after);
  }
  if (m.auto_before) m.before = 0;
  if (m.auto_after) m.after = 0;
  return m;
}

// CSS Align §4.1: self-start/end follow the subject's own writing mode.
// Its start on the container's cross axis can be either inline or block.
bool self_reversed(const Context& ctx, const GridPlacement& p) {
  const auto cross = ctx.axes.cross;
  if (!p.writing_mode && !p.rtl && !p.text_orientation)
    return cross.reversed != cross.flow_reversed;
  auto local = ctx.style;
  local.direction = FlexFlow::row;
  local.wrap = FlexWrap::nowrap;
  local.rtl = p.rtl.value_or(local.rtl);
  if (p.text_orientation) local.upright = *p.text_orientation == GridTextOrientation::upright;
  if (p.writing_mode) local.writing_mode = writing_mode(*p.writing_mode);
  const auto own = axes(local);
  return (own.main.horizontal == cross.horizontal ? own.main : own.cross).reversed;
}

Dimension dimension(const Element& element, const Style& s, Axis a, float basis, float inline_basis,
                    const EdgeSizes* resolved_padding) {
  const auto& placement = element.grid_placement();
  const auto& limits = placement.limits;
  const auto item = element.flex_item();
  Dimension d;
  auto padding = s.padding, margin = s.margin;
  if (!std::isfinite(inline_basis)) inline_basis = 0;
  if (resolved_padding) padding = *resolved_padding;
  else grid_detail::resolve_edges(padding, placement.padding, {inline_basis, inline_basis}, false);
  grid_detail::resolve_edges(margin, placement.margin, {inline_basis, inline_basis}, true);
  d.inset = sides(padding, a).sum() + sides(s.border_width, a).sum();
  d.margin = sides(margin, a, item.auto_margins);
  d.keyword = a.horizontal ? limits.width_keyword : limits.height_keyword;
  const float adjust = item.border_box ? d.inset : 0;
  auto pixels = [&](const std::optional<GridItemLimit>& limit, float fallback) {
    if (!limit) return fallback;
    if (limit->calculation) return std::isfinite(basis) ? limit->resolve(basis) : fallback;
    if (!limit->percent) return limit->pixels;
    return std::isfinite(basis) ? limit->pixels + basis * *limit->percent / 100 : fallback;
  };
  const bool w = a.horizontal;
  d.low = std::max(0.f, pixels(w ? limits.min_width : limits.min_height,
                             extent(s.min_size, a)) - adjust);
  d.high = std::max(d.low, pixels(w ? limits.max_width : limits.max_height,
                                 extent(s.max_size, a)) - adjust);
  const bool zero = w ? (item.zeros.width || placement.zeros.width)
                      : (item.zeros.height || placement.zeros.height);
  float preferred = extent(s.preferred_size, a);
  const auto pct = w ? s.percentage_size.width : s.percentage_size.height;
  if (pct) preferred = std::isfinite(basis) ? basis * *pct / 100 : -1;
  else if (!zero && preferred == 0) preferred = -1;
  preferred = pixels(w ? limits.width : limits.height, preferred);
  if (preferred >= 0) d.preferred = std::max(0.f, preferred - adjust);
  if (d.keyword == GridItemSizing::stretch && std::isfinite(basis))
    d.preferred = std::max(0.f, basis - d.inset - d.margin.sum());
  return d;
}

} // namespace cgpui::flex_detail
