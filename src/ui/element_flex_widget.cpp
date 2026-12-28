#include "element_flex_widget_internal.hpp"

#include "element_grid_layout_internal.hpp"
#include "cgpui/ui/element_image_nodes.hpp"
#include "cgpui/ui/element_text_nodes.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::flex_detail {

// The widget API measures margin boxes. Convert the CSS border-box
// allocation back to that contract before measuring line breaks.
void widget_constraints(LayoutInput& input, const Element* e, const Item& item, const Context& ctx) {
  const auto* widget = dynamic_cast<const GridIntrinsicMeasurement*>(e);
  if (!widget && !dynamic_cast<const LabelElement*>(e) && !dynamic_cast<const TextElement*>(e)) return;
  const auto* s = grid_detail::box_style(e);
  const auto [main, cross] = ctx.axes;
  const auto outer = [&](float border, Axis a, const Dimension& d) {
    return std::max(0.f, border - d.inset) + (s ? sides(s->padding, a).sum() + sides(s->margin, a).sum() : 0);
  };
  const float length = outer(item.main_size, main, item.main);
  float available = cross.inline_axis ? outer(cross_room(ctx, item.cross), cross, item.cross) : indefinite;
  // §9.4 fit-content can overflow the line at the longest word.
  if (cross.inline_axis && std::isfinite(available)) {
    const float low = widget ? (cross.horizontal ? widget->grid_min_content_width(input.scale)
        : widget->grid_min_content_height(input.scale).value_or(0.f)) :
        (cross.horizontal ? grid_detail::minimum_width(e, indefinite, input.scale) : 0.f);
    available = std::max(available, low);
  }
  input.constraints = {physical(main, length, 0), physical(main, length, available)};
}

// CSS placement keeps the border rectangle. Text drawing and caret
// geometry must not subtract margins again. A new widget layout clears it.
void TextBox::placed(const Element& item) {
  const auto* e = grid_detail::unwrap(&item);
  if (const auto* label = dynamic_cast<const LabelElement*>(e)) label->text_border_box_ = true;
  if (const auto* text = dynamic_cast<const TextElement*>(e)) text->text_border_box_ = true;
}

void ImageBox::placed(const Element& item, float inline_basis) {
  const auto* image = dynamic_cast<const ImageElement*>(grid_detail::unwrap(&item));
  if (!image) return;
  auto padding = image->style_state().base.padding;
  const float basis = std::isfinite(inline_basis) ? inline_basis : 0.f;
  grid_detail::resolve_edges(padding, item.grid_placement().padding, {basis, basis}, false);
  image->flex_padding_ = padding;
}

} // namespace cgpui::flex_detail
