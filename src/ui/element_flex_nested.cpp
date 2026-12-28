#include "element_flex_block_internal.hpp"
#include "element_flex_gap_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::flex_detail {

void block_probe(LayoutInput& input, const FlexElement& flex, Size basis, bool vertical,
                 const Dimension& width, const Dimension& height) {
  auto& limit = input.constraints.max_size;
  if (flex.position() == Position::relative)
    (vertical ? limit.height : limit.width) = vertical ? basis.height : basis.width;
  // A definite containing block resolves a percentage max-block-size
  // before line collection. Pass the basis, not the resolved cap, so a
  // fractional limit is applied once. Do not cap unconstrained overflow.
  const auto& sizes = flex.grid_placement().limits;
  const auto& cap = vertical ? sizes.max_width : sizes.max_height;
  const auto& d = vertical ? width : height;
  const float block = vertical ? basis.width : basis.height;
  if (cap && cap->has_percentage() && std::isfinite(block) && d.high + d.inset <= block)
    (vertical ? limit.width : limit.height) = block;
}

void child_percentage_basis(LayoutInput& input, const Item& item, const Context& ctx) {
  const auto main = ctx.axes.main;
  const auto& p = item.node->grid_placement();
  const bool vertical = p.writing_mode ? *p.writing_mode != GridWritingMode::horizontal_tb
                                       : ctx.style.writing_mode != FlexWritingMode::horizontal_tb;
  const auto& margins = item.cross.margin;
  const bool stretch = item.align == FlexAlign::stretch && item.auto_cross &&
                       !margins.auto_before && !margins.auto_after;
  const bool definite = main.horizontal == vertical ? item.definite_main
                                                    : item.cross.preferred.has_value() || stretch;
  input.indefinite_width = vertical && !definite;
  input.indefinite_height = !vertical && !definite;
}

// A flex container may have its own definite main size. Do not treat it
// as its content-based minimum when its parent's flex algorithm shrinks it.
Content nested_main_content(const FlexElement& nested, LayoutInput input, Axis axis) {
  const auto& style = *nested.css_style();
  const auto inner = axes(style);
  const auto cross = extent(input.constraints.max_size, inner.cross);
  Context ctx{input, style, inner, physical(axis, indefinite, cross)};
  resolve_gaps(ctx, indefinite, indefinite);
  std::vector<Item> items;
  for (const auto& child : nested.children()) {
    if (child->position() == Position::relative && !child->flex_item().collapsed)
      items.push_back(measure(*child, ctx));
  }
  const auto high = intrinsic_main(items, ctx, indefinite, GridItemSizing::automatic);
  const auto low = inner.main.inline_axis ? intrinsic_main(items, ctx, indefinite, GridItemSizing::min_content)
                                          : high;
  return {low, std::max(low, high), inner.main.inline_axis};
}

} // namespace cgpui::flex_detail
