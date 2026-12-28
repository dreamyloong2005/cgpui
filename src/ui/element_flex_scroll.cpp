#include "cgpui/ui/flex_scroll.hpp"

#include "element_flex_axes_internal.hpp"
#include "element_flex_clip_internal.hpp"
#include "element_grid_layout_internal.hpp"
#include "paint_clip_transform.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/grid_position_offsets.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui {
namespace {

struct Reach {
  float start, client, end_padding;
  bool reversed;
  float extra = 0;

  void include(float origin, float size, float before, float after, bool flow, float shift = 0) {
    const auto distance = reversed ? start - origin : origin + size - start - client;
    extra = std::max(extra, distance);
    if (!flow) return;
    // Relative positioning can extend the margin edge, but end padding
    // belongs to the original flow and does not move with the item.
    const auto margin_edge = distance + (reversed ? before : after);
    const auto normal = margin_edge + (reversed ? shift : -shift);
    extra = std::max({extra, margin_edge, normal + end_padding});
  }
};

struct ScrollArea {
  Reach x, y;
  Size content;
  bool from_right, from_bottom;

  void children(const Element& root, bool direct, bool horizontal = true, bool vertical = true,
                AffineTransform transform = {}) {
    if (const auto* flex = dynamic_cast<const FlexElement*>(&root)) {
      for (const auto& child : flex->children())
        if (!child->flex_item().collapsed) visit(*child, direct, horizontal, vertical, transform);
    } else if (const auto* block = dynamic_cast<const StyledElement*>(&root)) {
      for (const auto& child : block->children())
        if (child) visit(*child, direct, horizontal, vertical, transform);
    }
  }

  void visit(const Element& child, bool direct, bool horizontal, bool vertical, AffineTransform parent) {
    if (child.position() == Position::fixed || child.grid_placement().external_containing_block) return;
    const auto bounds = child.layout_bounds();
    if (!bounds) return;
    const auto* node = grid_detail::unwrap(&child);
    const auto* style = grid_detail::box_style(node);
    auto margin = style ? style->margin : EdgeSizes{};
    const auto& [p, size] = *bounds;
    const bool flow = direct && child.position() == Position::relative;
    const auto shift = flow ? grid_relative_offset(child, content, from_right, from_bottom) : Point{};
    if (horizontal) x.include(p.x, size.width, margin.left, margin.right, flow, shift.x);
    if (vertical) y.include(p.y, size.height, margin.top, margin.bottom, flow, shift.y);
    const auto transform = style ? compose(parent, style->transform) : parent;
    if (transform != AffineTransform::identity()) {
      const auto projected = transform_clip_rect_to_framebuffer_aabb(*bounds, transform);
      if (horizontal) x.include(projected.origin.x, projected.size.width, 0, 0, false);
      if (vertical) y.include(projected.origin.y, projected.size.height, 0, 0, false);
    }
    // A nested scrollport contributes its own border box but clips
    // descendant overflow on the axes which it scrolls.
    const auto& placement = child.grid_placement();
    if (!node || child.flex_item().containment.paint || (style && style->overflow == Overflow::hidden)) return;
    horizontal &= !placement.scrollable_x.value_or(false);
    vertical &= !placement.scrollable_y.value_or(false);
    if (horizontal || vertical) children(*node, false, horizontal, vertical, transform);
  }
};

} // namespace

Result<FlexScrollMetrics> flex_scroll_metrics(const Element& root) {
  const auto bounds = root.layout_bounds();
  const auto* style = grid_detail::box_style(&root);
  const auto* flex = dynamic_cast<const FlexElement*>(&root);
  if (!bounds || !style || (flex ? !flex->css_style() : !dynamic_cast<const StyledElement*>(&root)))
    return std::unexpected(Error{ErrorCode::invalid_argument, "expected a laid-out CSS Flex or block box"});
  const auto& [origin, size] = *bounds;
  const auto& border = style->border_width;
  const auto& padding = style->padding;
  const auto [w, h] = flex_detail::BlockClip::client(*style, size, root.flex_item().scrollbar_gutters);
  FlexStyle writing;
  if (!flex) {
    const auto& placement = root.grid_placement();
    writing.rtl = placement.rtl.value_or(false);
    writing.upright = placement.text_orientation == GridTextOrientation::upright;
    if (placement.writing_mode) writing.writing_mode = flex_detail::writing_mode(*placement.writing_mode);
  }
  const auto [main, cross] = flex_detail::axes(flex ? *flex->css_style() : writing);
  const auto x = main.horizontal ? main : cross;
  const auto y = main.horizontal ? cross : main;
  const bool rx = x.reversed, ry = y.reversed;
  ScrollArea area{{origin.x + border.left, w, rx ? padding.left : padding.right, rx},
                  {origin.y + border.top, h, ry ? padding.top : padding.bottom, ry},
                  {std::max(0.f, w - padding.left - padding.right),
                   std::max(0.f, h - padding.top - padding.bottom)},
                  rx != x.flow_reversed, ry != y.flow_reversed};
  area.children(root, true);
  const auto dx = area.x.extra, dy = area.y.extra;
  return FlexScrollMetrics{{w, h}, {w + dx, h + dy}, {rx ? -dx : 0, ry ? -dy : 0},
                           {rx ? 0 : dx, ry ? 0 : dy}};
}

} // namespace cgpui
