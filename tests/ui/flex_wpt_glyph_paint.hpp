#pragma once

#include "flex_wpt_relayout.hpp"
#include "cgpui/ui/paint.hpp"

namespace flex_wpt {

inline int paint_steps(std::istream& in) {
  if ((in >> std::ws).peek() != 'r') return 0;
  std::string command;
  int steps;
  if (!(in >> command >> steps) || command != "relayout" || steps < 1 || steps > 32)
    throw std::runtime_error("invalid paint snapshots");
  return steps;
}

inline cgpui::SolidRect solid_ink(const cgpui::PaintCommand& cmd) {
  using namespace cgpui;
  if (cmd.kind == PaintCommandKind::solid_rect && cmd.solid_rect.color.a == 1)
    return cmd.solid_rect;
  // Ahem's uppercase X has a square, full-em ink box. Only a single
  // unwrapped glyph in an unconstrained line uses the native label path.
  const auto& t = cmd.text;
  if (cmd.kind != PaintCommandKind::text || t.content != "X" || t.font.family != "Ahem" ||
      t.color.a != 1 || !(t.font_size > 0) || cmd.clip_rect)
    throw std::runtime_error("non-opaque or non-rectangular paint");
  return {.rect={t.bounds.origin, {t.font_size, t.font_size}}, .color=t.color};
}

} // namespace flex_wpt
