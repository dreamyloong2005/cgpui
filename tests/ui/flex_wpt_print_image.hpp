#pragma once

#include "cgpui/ui/element_image_nodes.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/paint.hpp"

#include <ostream>
#include <stdexcept>

namespace flex_wpt {

inline cgpui::Rect print_image(std::ostream& out, const cgpui::FlexElement& root,
                               const cgpui::Element& node, const cgpui::PaintCommand& cmd, bool first) {
  using namespace cgpui;
  const auto* image = dynamic_cast<const ImageElement*>(&node);
  if (!image || !root.css_style() || root.css_style()->writing_mode != FlexWritingMode::vertical_rl ||
      !root.css_style()->inline_flex || !node.grid_placement().scrollable_x.value_or(false))
    throw std::runtime_error("invalid vertical scrolling image in inline flex");
  const auto& draw = cmd.image;
  if (cmd.kind != PaintCommandKind::image || draw.source_rect || draw.tint ||
      !draw.asset.id.value || draw.asset.id != image->asset().id)
    throw std::runtime_error("unsupported printed image draw");
  if (first) out << draw.asset.logical_size.width << ' ' << draw.asset.logical_size.height << ' ';
  return draw.bounds;
}

} // namespace flex_wpt
