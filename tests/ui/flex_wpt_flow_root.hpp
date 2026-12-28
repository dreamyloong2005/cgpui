#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/element_style_nodes.hpp"

namespace flex_wpt {

// The isolated normal-flow controls need the same block formatter as
// the nested flex items. A single non-growing item gives us the layout
// host without making its auto block size definite. In quirks mode the
// initial containing block supplies the percentage fallback.
class DocumentBlock final : public cgpui::FlexElement {
 public:
  DocumentBlock(float width, float height, bool quirks) :
      FlexElement(cgpui::FlexStyle{.align_items=quirks ? cgpui::FlexAlign::stretch : cgpui::FlexAlign::start}) {
    set_box_style(cgpui::Style{.preferred_size={width, quirks ? 600.f : height}});
  }

  void append_flow(cgpui::AnyElement block, bool quirks) {
    // Stretch only the viewport proxy. The document block retains its
    // own auto height, so height:stretch and relative insets stay indefinite.
    if (quirks) {
      auto viewport = std::make_unique<cgpui::StyledElement>(cgpui::Style{}, std::move(block));
      viewport->set_flex_item({.grow=1, .quirks_percentage_height=true});
      append_child(std::move(viewport));
    } else append_child(std::move(block));
  }
};

} // namespace flex_wpt
