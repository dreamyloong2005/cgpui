#include "element_flex_static_internal.hpp"

#include <algorithm>

namespace cgpui::flex_detail {

Axes containing_axes(const Context& ctx) {
  // Logical inline and block axes, independent of the flex flow.
  return axes({.writing_mode=ctx.positioned_area ? ctx.positioned_mode : ctx.style.writing_mode,
               .rtl=ctx.positioned_area ? ctx.positioned_rtl : ctx.style.rtl,
               .upright=!ctx.positioned_area && ctx.style.upright});
}

namespace {

// Resolve a unit of free space to find the static margin-box anchor. The
// hypothetical flex item never uses justify-self (CSS Flexbox §4.1).
float anchor(const Context& ctx, const Element& child, Axis axis) {
  using A = FlexAlign;
  if (axis.horizontal == ctx.axes.main.horizontal)
    return distribute(ctx.style.justify_content, 1, 1, axis, false).start;
  auto align = child.flex_item().align_self;
  if (align == A::automatic) align = ctx.style.align_items;
  if (align == A::baseline) align = A::start;
  if (align == A::last_baseline) align = A::end;
  return offset(align, 1, axis, false, self_reversed(ctx, child.grid_placement()));
}

} // namespace

float static_margin_start(const Context& ctx, const Element& child, Axis axis, float outer) {
  const float flex_edge = axis.horizontal ? ctx.origin.x : ctx.origin.y;
  const float room = extent(ctx.content, axis);
  const float fraction = anchor(ctx, child, axis);
  const float bias = axis.reversed ? 1 - fraction : fraction;
  const float point = flex_edge + bias * room;
  const float aligned = point - bias * outer;
  const auto prop = child.flex_item();
  const auto cb = containing_axes(ctx);
  const bool in_line = cb.main.horizontal == axis.horizontal;
  const bool along = ctx.axes.main.inline_axis == in_line;
  const bool safe = along ? ctx.style.safe_justify :
      prop.align_self == FlexAlign::automatic ? ctx.style.safe_items : prop.safe_self;
  if (!safe) return aligned;

  // CSS Position §4.2: automatic insets define an inset-modified containing
  // block around the static anchor. Apply safety only after determining that
  // area, avoiding a change of available space (CSSWG issue 11934, tentative).
  const auto area = ctx.positioned_area.value_or(Rect{ctx.origin, ctx.content});
  const float low = axis.horizontal ? area.origin.x : area.origin.y;
  const float high = low + extent(area.size, axis);
  const float radius = std::max(0.f, std::min(point - low, high - point));
  const float start = bias == 0 ? point : bias == 1 ? low : point - radius;
  const float end = bias == 0 ? high : bias == 1 ? point : point + radius;
  if (outer <= end - start) return aligned;
  return (in_line ? cb.main : cb.cross).reversed ? end - outer : start;
}

} // namespace cgpui::flex_detail
