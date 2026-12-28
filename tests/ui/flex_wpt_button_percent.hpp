#pragma once

#include "cgpui/ui/element_button_nodes.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"

namespace flex_wpt {

// The surrounding block must see the actual control's percentage and
// definite sizes. Its anonymous flex container fills the allocated box
// and owns the UA border and padding, not a second copy of the sizes.
inline cgpui::AnyElement inline_button(const cgpui::Style& style, std::unique_ptr<cgpui::FlexElement> row) {
  using namespace cgpui;
  Style outer;
  outer.preferred_size = style.preferred_size;
  outer.percentage_size = style.percentage_size;
  Style contents;
  contents.padding = style.padding;
  contents.border_width = style.border_width;
  row->set_box_style(contents);
  return std::make_unique<ButtonElement>("", StyleState{.base=outer}, ClickHandler{}, std::move(row));
}

} // namespace flex_wpt
