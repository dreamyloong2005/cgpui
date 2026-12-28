#pragma once

#include "grid_wpt_style.hpp"
#include "cgpui/ui/paint.hpp"

#include <algorithm>
#include <iomanip>
#include <limits>

namespace grid_wpt {

// Compare the entire viewport and the ordered, clipped RGBA fills.
// Exact scroll dimensions also determine classic gutters and thumb
// proportions; no platform-specific scrollbar artwork is presumed.
inline std::string scrollport_commands(const Request& r, cgpui::Size client, cgpui::Size scroll,
                                       std::span<const cgpui::Rect> children) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  const auto s = style_for(b);
  const auto& p = s.padding;
  const auto& e = s.border_width;
  const float w = s.preferred_size.width + p.left + p.right;
  const float h = s.preferred_size.height + p.top + p.bottom;
  std::ostringstream out;
  out << std::setprecision(std::numeric_limits<float>::max_digits10)
      << w << ' ' << h << ' ' << client.width << ' ' << client.height << ' '
      << scroll.width << ' ' << scroll.height << ' ' << b.get("bar_width") << ' '
      << b.get("bar_height") << ':';
  PaintList paint;
  if (s.background_color) paint.fill_rect({{e.left, e.top}, {w, h}}, *s.background_color);
  if (s.border_color) {
    const auto color = *s.border_color;
    paint.fill_rect({{}, {w + e.left + e.right, e.top}}, color);
    paint.fill_rect({{0, e.top + h}, {w + e.left + e.right, e.bottom}}, color);
    paint.fill_rect({{0, e.top}, {e.left, h}}, color);
    paint.fill_rect({{e.left + w, e.top}, {e.right, h}}, color);
  }
  paint.push_clip({{e.left, e.top}, client});
  if (children.size() + 1 != r.boxes.size()) throw std::runtime_error("missing scroll child");
  for (std::size_t i = 0; i < children.size(); ++i) {
    const auto& n = r.boxes[i+1];
    if (!n.values.contains("fill_r")) continue;
    auto color = box_color(n, "fill_");
    color.a = n.values.at("fill_alpha");
    auto box = children[i];
    box.origin.x += e.left + p.left + n.get("margin_left");
    box.origin.y += e.top + p.top + n.get("margin_top");
    box.size.width -= n.get("margin_left");
    box.size.height -= n.get("margin_top");
    paint.fill_rect(box, color);
  }
  paint.pop_clip();
  for (const auto& command : paint.commands()) {
    if (command.kind != PaintCommandKind::solid_rect) throw std::runtime_error("invalid scroll fill");
    auto rect = command.solid_rect.rect;
    auto c = command.solid_rect.color;
    auto& [x, y] = rect.origin;
    auto& [width, height] = rect.size;
    if (const auto& clip = command.clip_rect) {
      const auto [origin, size] = *clip;
      const float right = std::min(x + width, origin.x + size.width);
      const float bottom = std::min(y + height, origin.y + size.height);
      x = std::max(x, origin.x);
      y = std::max(y, origin.y);
      width = right - x;
      height = bottom - y;
    }
    if (width > 0 && height > 0)
      out << ' ' << x << ' ' << y << ' ' << width << ' ' << height << ' '
          << c.r << ' ' << c.g << ' ' << c.b << ' ' << c.a;
  }
  return out.str();
}

} // namespace grid_wpt
