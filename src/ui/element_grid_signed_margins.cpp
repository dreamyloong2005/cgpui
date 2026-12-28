#include "element_grid_limits_internal.hpp"
#include "element_grid_flex_box_internal.hpp"

namespace cgpui::grid_detail {

float isolate_signed_margin(Style* style, bool width) {
  if (!style) return 0;
  auto& m = style->margin;
  const float sum = width ? m.left + m.right : m.top + m.bottom;
  if (sum >= 0) return 0;
  (width ? m.right : m.bottom) -= sum;
  return sum;
}

void trim_signed_margin(EdgeSizes& m, bool width, bool reverse, float extent) {
  auto& end = width ? (reverse ? m.left : m.right) : (reverse ? m.top : m.bottom);
  if (extent < 0) end -= extent;
}

// Layout rectangles cannot have a negative extent. When a definite
// border box is smaller than its negative margins, represent the signed
// box with a zero extent and keep the flow-start margin intact. This
// affects layout, wrapping, paint and hit testing together. The authored
// style and the pre-alignment track contributions are left untouched.
void Layout::fit_signed_margins(const Element& item, Size basis, bool rx, bool ry) {
  const auto* node = unwrap(&item);
  const auto* box = dynamic_cast<const StyledElement*>(node);
  auto* used = box ? box->grid_box_.get() : FlexBox::used(node);
  if (!used) return;
  auto& s = *used;
  auto& m = s.margin;
  if (m.left + m.right >= 0 && m.top + m.bottom >= 0) return;
  const auto padding = layout_insets(*node, s);
  const auto fit = [&](bool width, float& before, float& after, float edges, bool reverse) {
    if (before + after + edges >= 0) return;
    const auto size = preferred_item_size(item.grid_placement(), s, width,
                                          width ? basis.width : basis.height);
    if (!size) return;
    const float border = *size + edges;
    trim_signed_margin(m, width, reverse, border + before + after);
  };
  fit(true, m.left, m.right, padding.left + padding.right, rx);
  fit(false, m.top, m.bottom, padding.top + padding.bottom, ry);
}

} // namespace cgpui::grid_detail
