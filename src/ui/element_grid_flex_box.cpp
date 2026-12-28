#include "element_grid_flex_box_internal.hpp"
#include "element_grid_layout_internal.hpp"

#include <algorithm>

namespace cgpui::grid_detail {

// Grid §6.4: every percentage edge uses the Grid area's inline size,
// even if the child has its own definite width or is orthogonal.
void FlexBox::resolve(const Element& item, float basis, bool css) {
  const auto* flex = dynamic_cast<const FlexElement*>(unwrap(&item));
  if (!flex || !flex->css_style()) return;
  auto& used = flex->grid_box_;
  const auto& p = item.grid_placement();
  const auto any = [](const auto& e) { return e.top || e.bottom || e.left || e.right; };
  const auto& base = flex->box_style();
  if (!css || !(any(p.padding) || any(p.margin) || any(base.margin) || any(base.border_width))) {
    used.reset();
    return;
  }
  if (!used) used = std::make_unique<Style>();
  *used = base;
  resolve_edges(used->padding, p.padding, {basis, basis}, false);
  resolve_edges(used->margin, p.margin, {basis, basis}, true);
  if (p.auto_margins.left) used->margin.left = 0;
  if (p.auto_margins.right) used->margin.right = 0;
  if (p.auto_margins.top) used->margin.top = 0;
  if (p.auto_margins.bottom) used->margin.bottom = 0;
}

Style* FlexBox::used(const Element* node) {
  const auto* flex = dynamic_cast<const FlexElement*>(node);
  return flex ? flex->grid_box_.get() : nullptr;
}

EdgeSizes FlexBox::begin(const FlexElement& box, LayoutInput& input) {
  if (!input.parent_tracks || input.parent_tracks->subject != &box) box.grid_box_.reset();
  if (!box.grid_box_) return {};
  const auto margin = box.grid_box_->margin;
  auto& limits = input.constraints;
  for (auto* size : {&limits.min_size, &limits.max_size}) {
    size->width = std::max(0.f, size->width - (margin.left + margin.right));
    size->height = std::max(0.f, size->height - (margin.top + margin.bottom));
  }
  return margin;
}

LayoutOutput FlexBox::finish(const FlexElement& box, LayoutOutput result, EdgeSizes margin) {
  if (!box.grid_box_) return result;
  result.size.width = std::max(0.f, result.size.width + margin.left + margin.right);
  result.size.height = std::max(0.f, result.size.height + margin.top + margin.bottom);
  box.set_layout_bounds({.size = result.size});
  if (margin.left || margin.top) box.offset_layout_children({margin.left, margin.top});
  return result;
}

std::optional<Rect> FlexBox::border(const FlexElement& box) {
  auto bounds = box.layout_bounds();
  if (bounds && box.grid_box_) {
    const auto& m = box.grid_box_->margin;
    bounds->origin.x += m.left;
    bounds->origin.y += m.top;
    bounds->size.width = std::max(0.f, bounds->size.width - (m.left + m.right));
    bounds->size.height = std::max(0.f, bounds->size.height - (m.top + m.bottom));
  }
  return bounds;
}

} // namespace cgpui::grid_detail
