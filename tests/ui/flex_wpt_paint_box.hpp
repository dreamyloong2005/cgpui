#pragma once

#include "cgpui/ui/paint.hpp"

#include <cmath>
#include <istream>
#include <ostream>
#include <stdexcept>

namespace flex_wpt {

enum class BoxStream { ordinary, observed, image };

inline BoxStream box_stream(std::istream& in) {
  const auto marker = (in >> std::ws).peek();
  if (marker != 'i' && marker != 'o') return BoxStream::ordinary;
  std::string mode;
  in >> mode;
  if (mode == "image") return BoxStream::image;
  if (mode == "observed") return BoxStream::observed;
  throw std::runtime_error("invalid box paint mode");
}

inline int box_rgb(cgpui::Color c) {
  if (c.a != 1) throw std::runtime_error("nonopaque box color");
  const auto channel = [](float n) {
    if (!(n >= 0 && n <= 1)) throw std::runtime_error("invalid channel");
    return static_cast<int>(std::lround(n * 255));
  };
  return (channel(c.r) << 16) | (channel(c.g) << 8) | channel(c.b);
}

// A uniform rectangular stroke is one native command with an optional fill.
// Nonuniform borders already arrive as separate opaque PaintList rectangles.
inline bool write_stroke(std::ostream& out, const cgpui::PaintCommand& cmd) {
  using namespace cgpui;
  if (cmd.clip_stack.truncated)
    throw std::runtime_error("incomplete clip stack");
  if (cmd.kind == PaintCommandKind::image) return false; // Composition checked by write_bitmap.
  if (cmd.metadata != PaintMetadata{})
    throw std::runtime_error("unsupported box composition");
  if (cmd.kind == PaintCommandKind::solid_rect) return false;
  const auto& box = cmd.rounded_rect;
  const auto& r = box.radius;
  if (cmd.kind != PaintCommandKind::rounded_rect || !box.border_color || !(box.border_width > 0) ||
      r.top_left || r.top_right || r.bottom_left || r.bottom_right)
    throw std::runtime_error("unsupported native stroke");
  const auto rect = box.rect;
  out << ' ' << rect.origin.x << ' ' << rect.origin.y << ' ' << rect.size.width << ' '
      << rect.size.height << " B " << box.border_width << ' ' << box_rgb(*box.border_color)
      << ' ' << (box.fill_enabled ? box_rgb(box.color) : -1);
  return true;
}

} // namespace flex_wpt
