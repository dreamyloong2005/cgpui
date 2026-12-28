#include "element_flex_static_internal.hpp"
#include "element_flex_block_internal.hpp"

#include "element_grid_layout_internal.hpp"

#include <algorithm>

namespace cgpui::flex_detail {

// Flexbox §4.1: the static position is computed as the sole flex item,
// without flexible sizing, even when the real lines are full.
void place_absolute(Element& child, const Context& ctx) {
  const auto [main, cross] = ctx.axes;
  const auto* box = grid_detail::box_style(grid_detail::unwrap(&child));
  const Style empty;
  const auto& style = box ? *box : empty;
  auto input = ctx.input;
  input.constraints = {};
  // The natural size is only a probe. Publish the constrained layout
  // below unless layer traversal skips this entire collapsed branch.
  input.grid_observer = nullptr;
  input.flex_observer = nullptr;
  const auto natural = child.layout(input).size;
  const auto* nested = dynamic_cast<const FlexElement*>(grid_detail::unwrap(&child));
  const bool border_box = nested && nested->css_style();
  const auto area = ctx.positioned_area.value_or(Rect{ctx.origin, ctx.content});
  const auto [inset, set] = grid_detail::positioned_insets(child, area.size);
  const auto line = containing_axes(ctx).main;
  Size size;
  Point origin;
  Item block{};
  block.node = &child;
  block.props = child.flex_item();
  block.align = FlexAlign::flex_start;
  for (const auto a : {main, cross}) {
    const auto room = extent(area.size, a);
    const auto d = dimension(child, style, a, room, extent(area.size, line));
    const auto margin = sides(style.margin, a);
    const auto offsets = sides(inset, a, {});
    const bool low = a.horizontal ? set.left : set.top;
    const bool high = a.horizontal ? set.right : set.bottom;
    const bool before = (a.reversed ? high : low) || offsets.before != 0;
    const bool after = (a.reversed ? low : high) || offsets.after != 0;
    float automatic = extent(natural, a) - (border_box ? 0.f : margin.sum()) - d.inset;
    if (before && after) automatic = room - offsets.sum() - d.margin.sum() - d.inset;
    const float used = std::clamp(d.preferred.value_or(automatic), d.low, d.high) + d.inset;
    const bool definite = d.preferred.has_value() || (before && after);
    if (a.horizontal == main.horizontal) {
      block.main = d;
      block.main_size = used;
      block.definite_main = definite;
    } else {
      block.cross = d;
      block.cross_size = used;
      if (definite) block.cross.preferred = used - d.inset;
    }
    const float free = room - used - d.margin.sum();
    const float pos = before ? offsets.before : free - offsets.after;
    const float start = pos + d.margin.before;
    const float edge = a.horizontal ? area.origin.x : area.origin.y;
    (a.horizontal ? size.width : size.height) = used;
    (a.horizontal ? origin.x : origin.y) = before || after
        ? edge + (a.reversed ? room - start - used : start)
        : static_margin_start(ctx, child, a, used + d.margin.sum()) +
              (a.reversed ? d.margin.after : d.margin.before);
  }
  input.constraints = {size, size};
  if (!child.flex_item().collapsed) {
    input.grid_observer = ctx.input.grid_observer;
    input.flex_observer = ctx.input.flex_observer;
  }
  // Constrain the positioned border box, not the contents. Definite
  // descendants may overflow a zero-sized containing block.
  if (!place_block(block, input, ctx, origin)) {
    auto cb = current_block(ctx);
    cb.inline_basis = extent(area.size, line);
    layout_descendant(child, input, origin, cb);
  }
  child.place_layout({origin, size});
}

} // namespace cgpui::flex_detail
