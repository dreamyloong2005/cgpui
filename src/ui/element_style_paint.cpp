#include "ui_internal.hpp"

#include "element_layer_ordering.hpp"
#include "element_grid_visual_internal.hpp"
#include "element_grid_host_layers_internal.hpp"
#include "element_flex_layers_internal.hpp"
#include "element_flex_clip_internal.hpp"

namespace cgpui {

void StyledElement::paint(PaintList& paint_list) const {
  paint_layers(paint_list, nullptr);
}

void StyledElement::paint_layers(PaintList& paint_list, const Rect* decoration) const {
  const auto bounds = grid_detail::border_bounds(*this, grid_box_ != nullptr);
  const Style& base_style = style();
  paint_list.push_metadata(paint_metadata_for_style(base_style));
  const bool uses_hidden_overflow_clip =
      bounds.has_value() && base_style.overflow == Overflow::hidden;
  if (uses_hidden_overflow_clip && !flex_border_box_)
    paint_list.push_clip(base_style.clip_rect.value_or(*bounds));
  paint_styled_box_base(paint_list, decoration ? *decoration : bounds, base_style);
  const grid_detail::HostLayers scope(*this, grid_detail::Traversal::paint);
  if (uses_hidden_overflow_clip) {
    if (flex_border_box_ && !scope.separates_overflow())
      paint_list.push_clip(flex_detail::BlockClip::descendants(base_style, *bounds, flex_item().scrollbar_gutters));
    if (!flex_border_box_ && scope.separates_overflow()) paint_list.pop_clip();
  }
  const auto clip = grid_detail::containment_clip(*this, bounds);
  if (clip) paint_list.push_clip(*clip);
  const flex_detail::Layers flex_scope(*this, grid_detail::Traversal::paint);
  for (const Element* child : paint_ordered_children(children_, this)) {
    const auto layer_clip = scope.clip(child);
    if (layer_clip) paint_list.push_clip(*layer_clip);
    child->paint(paint_list);
    if (layer_clip) paint_list.pop_clip();
  }
  if (clip) paint_list.pop_clip();
  if (uses_hidden_overflow_clip && !scope.separates_overflow()) {
    paint_list.pop_clip();
  }
  paint_list.pop_metadata();
}

} // namespace cgpui
