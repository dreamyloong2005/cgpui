#pragma once

#include "grid_wpt_images.hpp"
#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/element_text_nodes.hpp"

#include <iomanip>

namespace grid_wpt {

// One native depth-first snapshot format for regular and lane checkLayout
// tests. Expected data attributes never enter the request.
inline std::string measured_bounds(const cgpui::StyledElement& root,
                                   std::optional<cgpui::Size> scroll = {}) {
  using namespace cgpui;
  std::ostringstream out, edges;
  edges << std::setprecision(9);
  out << std::setprecision(9);
  const auto emit = [&](auto&& self, const Element& e) -> void {
    const Rect rect = e.layout_bounds().value();
    const auto* label = dynamic_cast<const LabelElement*>(&e);
    const auto* text = dynamic_cast<const TextElement*>(&e);
    const auto& style = label ? label->style() : text ? text->style() : measured_style(e);
    const auto& m = style.margin;
    const auto& p = style.padding;
    edges << m.top << ' ' << m.right << ' ' << m.bottom << ' ' << m.left << ' '
          << p.top << ' ' << p.right << ' ' << p.bottom << ' ' << p.left << ' ';
    out << rect.origin.x + m.left << ' ' << rect.origin.y + m.top << ' '
        << rect.size.width - m.left - m.right << ' '
        << rect.size.height - m.top - m.bottom << ' ';
    if (const auto* s = dynamic_cast<const StyledElement*>(&e))
      for (const auto& child : s->children()) self(self, *child);
  };
  emit(emit, root);
  if (scroll) edges << ':' << scroll->width << ' ' << scroll->height;
  return out.str() + ":" + edges.str();
}

} // namespace grid_wpt
