#include "element_flex_css_internal.hpp"
#include "element_flex_legacy_internal.hpp"
#include "element_flex_ratio_internal.hpp"
#include "element_flex_block_internal.hpp"

#include "element_grid_ratio_internal.hpp"
#include "cgpui/ui/element_image_nodes.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::flex_detail {

bool auto_minimum(const Element& child, const Style& style, const FlexItem& props, bool width) {
  const auto& p = child.grid_placement();
  const auto scroll = width ? p.scrollable_x : p.scrollable_y;
  if (scroll.value_or(style.overflow == Overflow::hidden)) return false;
  if (width) return !props.zeros.min_width && !p.zeros.min_width &&
      style.min_size.width == 0 && !p.limits.min_width;
  return !props.zeros.min_height && !p.zeros.min_height &&
      style.min_size.height == 0 && !p.limits.min_height;
}

namespace {

float size_ratio(const Element* e, const FlexItem& item, const GridPlacement& p, Axis main) {
  const auto& hint = p.aspect_ratio;
  Size r{};
  if (const auto* image = dynamic_cast<const ImageElement*>(e); image && !item.svg_no_ratio &&
      (!hint || hint->prefer_natural || hint->width <= 0 || hint->height <= 0))
    r = grid_detail::image_ratio(*image, {});
  if ((r.width <= 0 || r.height <= 0) && hint) r = {hint->width, hint->height};
  if (r.width <= 0 || r.height <= 0) return 0;
  return main.horizontal ? r.width / r.height : r.height / r.width;
}

} // namespace

Item measure(Element& child, const Context& ctx, float edge_basis) {
  const auto* e = grid_detail::unwrap(&child);
  const auto* style = grid_detail::box_style(e);
  static const Style empty;
  const auto& s = style ? *style : empty;
  const auto& p = child.grid_placement();
  const auto [main, cross] = ctx.axes;
  const auto main_basis = extent(ctx.definite, main);
  const auto cross_basis = extent(ctx.definite, cross);
  Item item{&child, child.flex_item()};
  if (ctx.style.legacy_box) use_legacy_item(item.props);
  auto& m = item.main;
  auto& c = item.cross;
  const auto inline_basis = main.inline_axis ? main_basis : cross_basis;
  if (!std::isfinite(edge_basis)) edge_basis = inline_basis;
  m = dimension(child, s, main, main_basis, edge_basis);
  c = dimension(child, s, cross, cross_basis, edge_basis);
  limit_cross(item, ctx);
  // Flexbox §9.4 stretches a computed auto cross size only. An unresolved
  // percentage (including one in calc()) is indefinite, but not auto.
  item.auto_cross = !c.preferred && c.keyword == GridItemSizing::automatic &&
                    !(cross.horizontal ? s.percentage_size.width : s.percentage_size.height) &&
                    !(cross.horizontal ? p.limits.width : p.limits.height);
  const bool inherit = item.props.align_self == FlexAlign::automatic;
  item.align = inherit ? ctx.style.align_items : item.props.align_self;
  item.safe = inherit ? ctx.style.safe_items : item.props.safe_self;
  if (item.align == FlexAlign::normal) item.align = FlexAlign::stretch;
  item.ratio = size_ratio(e, item.props, p, main);
  // CSS Sizing §4.1: only a bare <ratio> follows box-sizing (even on images).
  item.ratio_border_box = item.props.border_box && p.aspect_ratio && !p.aspect_ratio->prefer_natural &&
                          p.aspect_ratio->width > 0 && p.aspect_ratio->height > 0;
  item.self_reversed = self_reversed(ctx, p);
  auto fixed = c.preferred;
  if (item.auto_cross && ctx.style.wrap == FlexWrap::nowrap && item.align == FlexAlign::stretch &&
      !c.margin.auto_before && !c.margin.auto_after && std::isfinite(cross_basis))
    fixed = cross_basis - c.margin.sum() - c.inset;
  auto probe = ctx.input;
  probe.constraints = {};
  if (ctx.style.wrap != FlexWrap::nowrap && std::isfinite(cross_basis)) {
    probe.constraints.max_size = physical(main, indefinite, cross_room(ctx, c));
  }
  if (fixed) {
    *fixed = std::clamp(*fixed, c.low, c.high);
    const auto value = *fixed + c.inset;
    probe.constraints = {physical(main, 0, value), physical(main, indefinite, value)};
  }
  if (!fixed && !main.inline_axis && std::isfinite(cross_basis) &&
      dynamic_cast<const GridIntrinsicMeasurement*>(e))
    probe.constraints.max_size = physical(main, indefinite, std::max(0.f, cross_basis - c.inset));
  float minimum, content;
  const auto* nested = dynamic_cast<const FlexElement*>(e);
  if (const auto sizes = table_content(item, e, ctx, fixed)) {
    minimum = sizes->minimum;
    content = sizes->maximum;
  } else if (nested && nested->css_style() && axes(*nested->css_style()).main.horizontal == main.horizontal &&
      (m.preferred || (main.inline_axis && !item.ratio && m.keyword == GridItemSizing::automatic))) {
    const auto sizes = nested_main_content(*nested, probe, main);
    minimum = sizes.minimum;
    content = sizes.maximum;
  } else if (const auto* block = plain_block(e)) {
    const float room = extent(probe.constraints.max_size, cross) - c.inset;
    const auto sizes = block_content(*block, main, fixed.value_or(std::max(0.f, room)), probe);
    minimum = sizes.minimum;
    content = sizes.maximum;
    if (!fixed && item.ratio > 0 && !main.inline_axis) fixed = block_content(*block, cross, indefinite, probe).maximum;
  } else {
    const float outer = extent(child.layout(probe).size, main);
    const float extra = nested && nested->css_style() ? m.inset :
        sides(s.padding, main).sum() + sides(s.margin, main).sum();
    content = std::max(0.f, outer - extra);
    minimum = main.horizontal ? grid_detail::minimum_width(&child, outer, probe.scale)
        : grid_detail::vertical_minimum(child, probe.scale).value_or(outer);
    minimum = std::max(0.f, minimum - extra);
  }
  transfer_ratio(item, main, fixed, inline_basis, minimum, content);
  const auto upper = main.horizontal ? p.limits.max_width_keyword : p.limits.max_height_keyword;
  if (upper == GridItemSizing::min_content) m.high = std::max(minimum, m.low);
  if (upper == GridItemSizing::max_content) m.high = std::max(content, m.low);
  if (m.keyword == GridItemSizing::min_content) m.preferred = minimum;
  if (m.keyword == GridItemSizing::max_content) m.preferred = content;
  if (m.keyword == GridItemSizing::fit_content)
    m.preferred = std::clamp(main_basis - m.inset - m.margin.sum(), minimum, std::max(minimum, content));
  const float base = base_size(item, main_basis, minimum, content);
  const auto& b = item.props.basis;
  item.definite_main = std::isfinite(main_basis) ||
      (b.kind == FlexBasisKind::length && !b.percentage && b.percent == 0) ||
      (b.kind == FlexBasisKind::automatic && m.preferred.has_value());
  item.min_content = minimum;
  item.max_content = content;
  const float table_floor = item.table_cross ? m.low : 0.f;
  if ((main.horizontal ? p.limits.width_floor : p.limits.height_floor) == GridAreaMinimum::fit_content)
    m.low = std::clamp(main_basis - m.inset - m.margin.sum(), minimum, std::max(minimum, content));
  else if (main.horizontal ? item.props.min_width_max_content : item.props.min_height_max_content)
    m.low = content;
  else if (main.horizontal ? p.limits.min_width_min_content : p.limits.min_height_min_content)
    m.low = minimum;
  else if (auto_minimum(child, s, item.props, main.horizontal)) {
    const auto& cap = main.horizontal ? p.limits.max_width : p.limits.max_height;
    item.cyclic_image_min = !std::isfinite(main_basis) && dynamic_cast<const ImageElement*>(e) &&
                            cap && cap->has_percentage();
    m.low = std::min({minimum, m.high, m.preferred.value_or(indefinite)});
  }
  m.low = std::max(m.low, table_floor);
  m.high = std::max(m.high, m.low);
  item.lengths = {base, std::clamp(base, m.low, m.high), m.low, m.high,
                  m.inset + m.margin.sum(), item.props.grow, item.props.shrink};
  return item;
}

} // namespace cgpui::flex_detail
