#pragma once

#include "cgpui/ui/paint.hpp"

#include <cmath>
#include <ostream>
#include <stdexcept>

namespace flex_wpt::position_detail {

inline int rgb24(cgpui::Color c) {
  const auto byte = [](float v) {
    if (!(v >= 0 && v <= 1)) throw std::runtime_error("invalid positioned color");
    return static_cast<int>(std::lround(v * 255));
  };
  if (c.a != 1) throw std::runtime_error("translucent positioned color");
  return (byte(c.r) << 16) | (byte(c.g) << 8) | byte(c.b);
}

// Retain the background and stroke in the same command: group opacity
// applies to their composed pixels, not once for each overlapping fill.
inline void draw(std::ostream& out, const cgpui::PaintCommand& cmd) {
  using namespace cgpui;
  if (cmd.clip_rect || cmd.metadata.transform != AffineTransform::identity())
    throw std::runtime_error("unsupported positioned clip or transform");
  Rect rect;
  int fill = -1, edge = -1;
  float width = 0;
  if (cmd.kind == PaintCommandKind::solid_rect) {
    rect = cmd.solid_rect.rect;
    fill = rgb24(cmd.solid_rect.color);
  } else if (cmd.kind == PaintCommandKind::rounded_rect) {
    const auto& box = cmd.rounded_rect;
    const auto& r = box.radius;
    if (r.top_left || r.bottom_left || r.top_right || r.bottom_right ||
        !(box.border_width > 0) || !box.border_color)
      throw std::runtime_error("unsupported positioned stroke");
    rect = box.rect;
    if (box.fill_enabled) fill = rgb24(box.color);
    edge = rgb24(*box.border_color);
    width = box.border_width;
  } else throw std::runtime_error("non-rectangular positioned draw");
  out << ' ' << rect.origin.x << ' ' << rect.origin.y << ' ' << rect.size.width << ' '
      << rect.size.height << ' ' << fill << ' ' << width << ' ' << edge << ' ' << cmd.metadata.opacity;
}

} // namespace flex_wpt::position_detail
