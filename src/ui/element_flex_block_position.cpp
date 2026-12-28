#include "element_flex_block_internal.hpp"
#include "element_flex_widget_internal.hpp"
#include "element_grid_layout_internal.hpp"

#include <algorithm>

namespace cgpui::flex_detail {

Size block_client(const Item& item, Axis main) {
  const auto space = physical(main, item.main_size - item.main.inset, item.cross_size - item.cross.inset);
  const auto bars = item.props.scrollbar_gutters;
  return {std::max(0.f, space.width - std::max(0.f, bars.width)),
          std::max(0.f, space.height - std::max(0.f, bars.height))};
}

void layout_descendant(const Element& node, LayoutInput input, Point origin, ContainingBlock cb) {
  if (const auto* flex = dynamic_cast<const FlexElement*>(grid_detail::unwrap(&node)); flex && flex->css_style()) {
    if (cb.area) {
      cb.area->origin.x -= origin.x;
      cb.area->origin.y -= origin.y;
    }
    input.positioned_block = &cb;
  }
  (void)node.layout(input);
  TextBox::placed(node);
  ImageBox::placed(node, cb.inline_basis);
}

Point positioned_origin(const Element& child, const Box& box, Rect area, Point fallback) {
  const auto [e, set] = grid_detail::positioned_insets(child, area.size);
  const auto& m = box.margin;
  if (set.left || e.left) fallback.x = area.origin.x + e.left + m.left;
  else if (set.right || e.right)
    fallback.x = area.origin.x + area.size.width - box.size.width - e.right - m.right;
  if (set.top || e.top) fallback.y = area.origin.y + e.top + m.top;
  else if (set.bottom || e.bottom)
    fallback.y = area.origin.y + area.size.height - box.size.height - e.bottom - m.bottom;
  return fallback;
}

} // namespace cgpui::flex_detail
