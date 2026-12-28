#include "cgpui/ui/element_layout_nodes.hpp"

#include "element_flex_layers_internal.hpp"
#include "element_flex_clip_internal.hpp"
#include "element_grid_flex_box_internal.hpp"
#include "element_layer_ordering.hpp"
#include "styled_box_paint_internal.hpp"
#include "ui_paint_internal.hpp"

namespace cgpui {

void FlexElement::paint(PaintList& list) const {
  const auto bounds = grid_detail::FlexBox::border(*this);
  list.push_metadata(paint_metadata_for_style(box_style_));
  paint_styled_box_base(list, bounds, box_style_);
  const bool clip = bounds && box_style_.overflow == Overflow::hidden;
  if (clip) list.push_clip(css_
      ? flex_detail::BlockClip::descendants(box_style_, *bounds, flex_item().scrollbar_gutters)
      : box_style_.clip_rect.value_or(*bounds));
  const flex_detail::Layers scope(*this, grid_detail::Traversal::paint);
  for (auto* child : paint_ordered_children(children_, this)) child->paint(list);
  if (clip) list.pop_clip();
  list.pop_metadata();
}

} // namespace cgpui
