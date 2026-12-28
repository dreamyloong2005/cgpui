#include "cgpui/ui/element_layout_nodes.hpp"

#include "element_layer_ordering.hpp"
#include "styled_box_paint_internal.hpp"
#include "ui_paint_internal.hpp"

namespace cgpui {

void VerticalStackElement::paint(PaintList& paint_list) const {
  paint_list.push_metadata(paint_metadata_for_style(box_style_));
  paint_styled_box_base(paint_list, layout_bounds(), box_style_);
  for (const Element* child : paint_ordered_children(children_)) {
    child->paint(paint_list);
  }
  paint_list.pop_metadata();
}

} // namespace cgpui
