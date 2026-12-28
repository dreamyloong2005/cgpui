#pragma once

#include "grid_wpt_protocol.hpp"
#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/paint.hpp"

#include <cmath>

namespace grid_wpt {

// The WPT host paints one flat root background, never a clip on the
// descendants. CGPUI supplies the measured border box and resolved edges.
// The ordinary StyledElement then paints its own borders and descendants.
inline void content_fill(cgpui::PaintList& list, const cgpui::GridElement& root, const Box& b) {
  using namespace cgpui;
  if (!b.values.contains("content_fill_r") && !b.values.contains("content_fill_g") &&
      !b.values.contains("content_fill_b")) return;
  const auto& style = root.style();
  const auto& m = style.margin;
  const auto& p = style.padding;
  const auto& w = style.border_width;
  if (style.background_color || !root.layout_bounds() || m.left || m.right || m.top || m.bottom)
    throw std::runtime_error("ambiguous Grid root background");
  for (const auto edge : {p.left, p.right, p.top, p.bottom, w.left, w.right, w.top, w.bottom})
    if (!std::isfinite(edge) || edge < 0) throw std::runtime_error("invalid Grid background inset");
  const auto [origin, size] = *root.layout_bounds();
  const Size content{size.width - (w.left + p.left + p.right + w.right),
                     size.height - (w.top + p.top + p.bottom + w.bottom)};
  if (!(content.width >= 0 && content.height >= 0))
    throw std::runtime_error("inconsistent Grid background bounds");
  const auto channel = [&](const char* key) {
    const auto value = b.get(key, -1);
    if (!(0 <= value && value <= 255 && value == std::floor(value)))
      throw std::runtime_error("invalid Grid background color");
    return static_cast<int>(value);
  };
  const auto color = rgb(channel("content_fill_r"), channel("content_fill_g"), channel("content_fill_b"));
  list.fill_rect({{origin.x + w.left + p.left, origin.y + w.top + p.top}, content}, color);
}

} // namespace grid_wpt
