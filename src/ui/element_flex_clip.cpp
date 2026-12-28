#include "element_flex_clip_internal.hpp"

#include "cgpui/ui/element_style_nodes.hpp"

#include <algorithm>

namespace cgpui::flex_detail {

void BlockClip::placed(const StyledElement& block) {
  block.flex_border_box_ = true;
}

Size BlockClip::client(const Style& style, Size border, Size gutters) {
  const auto& e = style.border_width;
  return {std::max(0.f, border.width - e.left - e.right - std::max(0.f, gutters.width)),
          std::max(0.f, border.height - e.top - e.bottom - std::max(0.f, gutters.height))};
}

Rect BlockClip::descendants(const Style& style, Rect border, Size gutters) {
  if (style.clip_rect) return *style.clip_rect;
  // CSS Overflow §3: a scrollport ends at the padding edge. Only
  // descendants are clipped; the box still paints its own border.
  const auto& e = style.border_width;
  border.origin.x += e.left;
  border.origin.y += e.top;
  border.size = client(style, border.size, gutters);
  return border;
}

} // namespace cgpui::flex_detail
