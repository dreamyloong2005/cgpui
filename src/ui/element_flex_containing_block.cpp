#include "element_flex_block_internal.hpp"

#include <algorithm>

namespace cgpui::flex_detail {

ContainingBlock current_block(const Context& ctx) {
  const auto line = ctx.axes.main.inline_axis ? ctx.axes.main : ctx.axes.cross;
  return {ctx.positioned_area, ctx.positioned_mode, ctx.positioned_rtl, extent(ctx.content, line)};
}

void establish_block(Context& ctx, const FlexElement& root, const ContainingBlock* ancestor, EdgeSizes padding) {
  const auto& box = root.box_style();
  ctx.origin = {padding.left + box.border_width.left, padding.top + box.border_width.top};
  if (ancestor && ancestor->area && !root.grid_placement().relative_container && root.position() != Position::absolute) {
    ctx.positioned_area = ancestor->area;
    ctx.positioned_mode = ancestor->mode;
    ctx.positioned_rtl = ancestor->rtl;
    return;
  }
  ctx.positioned_mode = ctx.style.writing_mode;
  const auto& line = ctx.axes.main.inline_axis ? ctx.axes.main : ctx.axes.cross;
  ctx.positioned_rtl = (line.reversed != line.flow_reversed) != line.line_left_bottom;
  if (root.grid_placement().relative_container || root.position() == Position::absolute)
    ctx.positioned_area = Rect{{box.border_width.left, box.border_width.top},
        {ctx.content.width + padding.left + padding.right, ctx.content.height + padding.top + padding.bottom}};
}

// Only a new containing block replaces the inherited axes and padding box.
ContainingBlock descendant_area(const Element& node, const Style& s, Rect local, ContainingBlock cb) {
  const auto& p = node.grid_placement();
  if (p.relative_container || node.position() == Position::absolute) {
    const auto& b = s.border_width;
    cb.area = Rect{{b.left, b.top}, {std::max(0.f, local.size.width - b.left - b.right),
                                    std::max(0.f, local.size.height - b.top - b.bottom)}};
    if (p.writing_mode) cb.mode = writing_mode(*p.writing_mode);
    cb.rtl = p.rtl.value_or(cb.rtl);
    if ((cb.mode == FlexWritingMode::vertical_lr || cb.mode == FlexWritingMode::vertical_rl) &&
        p.text_orientation == GridTextOrientation::upright) cb.rtl = false;
  } else if (cb.area) {
    cb.area->origin.x -= local.origin.x;
    cb.area->origin.y -= local.origin.y;
  }
  return cb;
}

} // namespace cgpui::flex_detail
