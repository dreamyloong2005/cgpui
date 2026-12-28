#include "element_flex_block_internal.hpp"
#include "element_flex_gap_internal.hpp"
#include "element_grid_layout_internal.hpp"
#include "text_style_inheritance.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::flex_detail {
namespace {
using K = GridItemSizing;

struct Limits {
  K minimum, maximum;
  bool active() const { return minimum != K::automatic || maximum != K::automatic; }
  void apply(Dimension& d, float low, float high, float available) const {
    high = std::max(low, high);
    if (minimum == K::min_content) d.low = low;
    if (minimum == K::max_content) d.low = high;
    if (minimum == K::fit_content) d.low = std::clamp(available, low, high);
    if (maximum == K::min_content) d.high = low;
    if (maximum == K::max_content) d.high = high;
    d.high = std::max(d.high, d.low);
  }
};

Limits limits(const Element& e, Axis axis) {
  const auto& l = e.grid_placement().limits;
  const auto item = e.flex_item();
  const bool x = axis.horizontal;
  K low = K::automatic;
  if (x ? l.min_width_min_content : l.min_height_min_content) low = K::min_content;
  if (x ? item.min_width_max_content : item.min_height_max_content) low = K::max_content;
  if ((x ? l.width_floor : l.height_floor) == GridAreaMinimum::fit_content) low = K::fit_content;
  return {low, x ? l.max_width_keyword : l.max_height_keyword};
}

Content contribution(const Element& node, Axis a, LayoutInput input, float other = indefinite) {
  const auto* e = grid_detail::unwrap(&node);
  if (auto* block = plain_block(e)) return block_content(*block, a, other, input);
  input.constraints = {};
  const float total = extent(node.layout(input).size, a);
  const auto* style = grid_detail::box_style(e);
  const float extra = style ? sides(style->margin, a).sum() + sides(style->padding, a).sum() : 0;
  auto small = total;
  if (const auto* widget = dynamic_cast<const GridIntrinsicMeasurement*>(e)) {
    small = a.horizontal ? widget->grid_min_content_width(input.scale)
                         : widget->grid_min_content_height(input.scale).value_or(total);
  }
  return {std::max(0.f, small - extra), std::max(0.f, total - extra)};
}

} // namespace

void limit_cross(Item& item, const Context& ctx) {
  const auto a = ctx.axes.cross;
  const auto l = limits(*item.node, a);
  if (!l.active()) return;
  auto& d = item.cross;
  const auto sizes = contribution(*item.node, a, ctx.input);
  l.apply(d, sizes.minimum, sizes.maximum, cross_room(ctx, d) - d.inset);
}

// Intrinsic constraints are queried before applying a preferred length.
// Resolve the inline axis first: a narrower line changes the block contribution.
void intrinsic_constraints(const FlexElement& root, Dimension& m, Dimension& c, LayoutInput input,
                           const Style& inherited) {
  const auto& style = *root.css_style();
  auto [main, cross] = axes(style);
  const auto ml = limits(root, main), cl = limits(root, cross);
  const bool column = !main.inline_axis;
  const bool min_inline = column && (c.keyword == K::min_content || cl.minimum == K::min_content ||
                                     cl.maximum == K::min_content);
  if (!ml.active() && !cl.active() && !min_inline) return;
  const auto text = merge_inherited_text_style(inherited, root.box_style());
  Context ctx{input, style, {main, cross}, physical(main, m.preferred.value_or(indefinite), indefinite)};
  resolve_gaps(ctx, indefinite, indefinite);
  std::vector<Item> items;
  float small = 0, large = 0;
  for (const auto& child : root.children()) {
    if (child->position() != Position::relative || child->flex_item().collapsed) continue;
    child->inherit_text_style(text);
    auto& item = items.emplace_back(measure(*child, ctx));
    if (!column) continue;
    const auto& d = item.cross;
    auto sizes = contribution(*child, cross, input, item.main.preferred.value_or(indefinite));
    const auto outer = [&](float size) {
      return std::clamp(d.preferred.value_or(size), d.low, d.high) + d.inset + d.margin.sum();
    };
    small = std::max(small, outer(sizes.minimum));
    large = std::max(large, outer(sizes.maximum));
  }
  if (column) {
    cl.apply(c, small, large, extent(input.constraints.max_size, cross));
    if (c.keyword == K::min_content) c.preferred = small;
    ctx.definite = physical(main, indefinite, std::clamp(c.preferred.value_or(large), c.low, c.high));
    for (auto& item : items) item = measure(*item.node, ctx);
  }
  const auto low = intrinsic_main(items, ctx, indefinite, K::min_content);
  const auto high = intrinsic_main(items, ctx, indefinite, K::max_content);
  ml.apply(m, low, high, extent(input.constraints.max_size, main) - m.inset);
  if (column && style.wrap != FlexWrap::nowrap && ml.minimum == K::max_content && m.preferred) {
    // A definite target can force column breaks during intrinsic sizing.
    ctx.content = physical(main, *m.preferred, extent(ctx.definite, cross));
    m.low = wrapped_extent(items, ctx);
    m.high = std::max(m.low, m.high);
  }
  if (column && m.keyword == K::min_content) m.preferred = high;
  if (column && ml.maximum == K::min_content) m.high = std::max(m.low, high);
  if (!column && !cl.active()) return;
  ctx.content = physical(main, std::clamp(m.preferred.value_or(high), m.low, m.high), indefinite);
  const auto lines = sized_lines(items, ctx);
  float total = ctx.line_gap * static_cast<float>(lines.empty() ? 0 : lines.size() - 1);
  for (auto& line : lines) total += line.cross;
  if (!column || !min_inline) cl.apply(c, total, total, extent(input.constraints.max_size, cross));
}

} // namespace cgpui::flex_detail
