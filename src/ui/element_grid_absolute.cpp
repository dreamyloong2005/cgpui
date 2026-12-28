#include "element_grid_layout_internal.hpp"
#include "element_grid_absolute_size_internal.hpp"
#include "element_grid_position_internal.hpp"
#include "element_grid_static_area_internal.hpp"
#include "element_grid_static_block_internal.hpp"
#include "element_grid_overflow_policy_internal.hpp"
namespace cgpui::grid_detail {

void Layout::position_absolute(Element& child, StaticAnchor source, std::optional<Rect> cb) {
  auto& [anchor, anchor_right, static_grid, block_width, block_rtl, cb_rtl] = source;
  const auto& p = child.grid_placement();
  const auto& pad = root_.style().padding;
  Edges x{-pad.left, box_.content.width + pad.right};
  Edges y{-pad.top, box_.content.height + pad.bottom};
  // Position §2.1.1: retain the original CB before grid-line adjustments.
  Edges limit_x = x, limit_y = y;
  const auto reverse = [](Edges e, float size) { return Edges{size - e.end, size - e.start}; };
  const bool rx = block_width ? cb_rtl : t_.axis_reversed(horizontal_);
  const bool ry = t_.axis_reversed(!horizontal_);
  if (!cb) cb = p.external_containing_block;
  if (cb) {
    const auto left = cb->origin.x - box_.content_offset.x;
    const auto top = cb->origin.y - box_.content_offset.y;
    limit_x = x = {left, left + cb->size.width};
    limit_y = y = {top, top + cb->size.height};
  } else if (child.position() == Position::absolute) {
    if (host_ == GridLayoutHost::scrollport || overflow_axes(root_, &style_).scrollable()) {
      extend_scroll_limit(limit_x, rx);
      extend_scroll_limit(limit_y, ry);
    }
    if (!in_flow_extent_) in_flow_extent_ = scroll_size(true);
    const auto [width, height] = *in_flow_extent_;
    if (rx) x = reverse(x, box_.content.width);
    if (ry) y = reverse(y, box_.content.height);
    auto& in = horizontal_ ? x : y;
    auto& block = horizontal_ ? y : x;
    in = positioned_edges(p.column, p.area, spec_.columns, columns_.offsets,
                          columns_.inherited ? columns_.inherited_sizes : columns_.sizes,
                          plan_.before_columns, in, horizontal_ ? width : height, columns_.sizing);
    block = positioned_edges(p.row, p.area, spec_.rows, rows_.offsets,
                             rows_.inherited ? rows_.inherited_sizes : rows_.sizes,
                             plan_.before_rows, block, horizontal_ ? height : width, rows_.sizing);
    if (rx) x = reverse(x, box_.content.width);
    if (ry) y = reverse(y, box_.content.height);
  }
  resolve_item_edges(child, horizontal_ ? positive(x.end - x.start) : positive(y.end - y.start), t_.automatic_minimum);
  LayoutInput input = input_;
  const Size area{positive(x.end - x.start), positive(y.end - y.start)};
  const auto [inset, flags] = positioned_insets(child, area);
  // Clamp only the size: an end inset may pass the opposite edge.
  Size available{x.end - x.start - inset.left - inset.right,
                 y.end - y.start - inset.top - inset.bottom};
  input.constraints = {.max_size = {positive(available.width), positive(available.height)}};
  const auto [l, r, t, b] = flags;
  const Rect block{{x.start + box_.content_offset.x, y.start + box_.content_offset.y}, area};
  const auto& flow = block_width ? static_block_style(block_rtl) : t_;
  const auto align_x = !l && !r ? static_alignment(flow, child, horizontal_) :
      source.inset_alignment(positioned_fallback(horizontal_ ? p.justify_self : p.align_self), t_, child, horizontal_);
  const auto align_y = !t && !b ? static_alignment(flow, child, !horizontal_) :
      source.inset_alignment(positioned_fallback(horizontal_ ? p.align_self : p.justify_self), t_, child, !horizontal_);
  auto parent = parent_for({.element = &child}); // no in-flow track ranges
  if (t_.automatic_minimum) {
    if (static_grid) {
      const auto& host = static_grid->grid_template();
      const bool h = host.writing_mode == GridWritingMode::horizontal_tb;
      fit_static_grid(input.constraints.max_size, host, flags, static_alignment(host, child, h),
                      static_alignment(host, child, !h), static_grid_area(*static_grid), block);
    } else if (block_width) {
      fit_static_grid(input.constraints.max_size, flow, flags, align_x, align_y, source.block_rect(), block);
    } else if (anchor && !l && !r && horizontal_) {
      const float start = anchor->x - box_.content_offset.x;
      input.constraints.max_size.width = positive(anchor_right ? start - x.start : x.end - start);
    } else if (!anchor && p.external_containing_block) {
      fit_static_grid(input.constraints.max_size, t_, flags, align_x, align_y,
                      {box_.content_offset, box_.content}, *p.external_containing_block);
    }
    fit_positioned_item(*this, child, input, parent, area, flags, align_x, align_y);
  }
  const auto size = child.layout(input).size;
  if (static_grid && (!l && !r || !t && !b))
    anchor = static_grid_origin(*static_grid, child, size, box_.content_offset, limit_x, limit_y);
  if (block_width) anchor = source.block_origin(size, align_x, align_y, box_.content_offset, limit_x, limit_y);
  // §10.2: an external containing block sizes the box, but both insets
  // auto align it in the grid content box, independently on each axis.
  if (p.external_containing_block && !l && !r) { x.start = 0; available.width = box_.content.width; }
  if (p.external_containing_block && !t && !b) { y.start = 0; available.height = box_.content.height; }
  const auto& m = p.auto_margins;
  const PositionedAxis ax{l, r, rx, m.left, m.right, horizontal_};
  const PositionedAxis ay{t, b, ry, m.top, m.bottom, !horizontal_};
  const float left = ax.position(align_x, x.start + inset.left, available.width, size.width, limit_x,
                                 horizontal_ ? p.unsafe_justify_self : p.unsafe_align_self);
  const float top = ay.position(align_y, y.start + inset.top, available.height, size.height, limit_y,
                                horizontal_ ? p.unsafe_align_self : p.unsafe_justify_self);
  child.place_layout({{anchor && !l && !r ? anchor->x - (anchor_right ? size.width : 0) : box_.content_offset.x + left,
                       anchor && !t && !b ? anchor->y : box_.content_offset.y + top}, size});
}

} // namespace cgpui::grid_detail
