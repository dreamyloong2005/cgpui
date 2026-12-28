#pragma once

#include "cgpui/ui/element_grid.hpp"
#include "grid_wpt_glyphs.hpp"

#include <iomanip>
#include <limits>

namespace grid_wpt {

// Preserve translucent leaves and rounded strokes. The ordinary raster
// adapter deliberately rejects both; these pairs compare native commands.
inline std::string contained_paint(const cgpui::GridElement& root) {
  using namespace cgpui;
  const auto [origin, size] = root.layout_bounds().value();
  if (origin.x || origin.y) throw std::runtime_error("unexpected containment origin");
  std::ostringstream out;
  out << std::setprecision(std::numeric_limits<float>::max_digits10)
      << size.width << ' ' << size.height;
  const auto color = [&](Color c) {
    if (c.a != 1) throw std::runtime_error("expected opaque ink");
    for (float v : {c.r, c.g, c.b}) {
      if (!(v >= 0 && v <= 1)) throw std::runtime_error("invalid containment color");
      out << ' ' << std::lround(v * 255);
    }
  };
  PaintList list;
  root.paint(list);
  GlyphCache cache;
  for (const auto& cmd : list.commands()) {
    const auto alpha = cmd.metadata.opacity;
    if (cmd.clip_rect || cmd.clip_stack.full_depth || cmd.composition_stack.truncated ||
        cmd.metadata != PaintMetadata{.opacity=alpha} ||
        cmd.composition_stack.current_metadata != cmd.metadata)
      throw std::runtime_error("unexpected contained clipping or transform");
    for (const auto& meta : cmd.composition_stack.entries)
      if (meta != PaintMetadata{} && meta != cmd.metadata)
        throw std::runtime_error("unexpected ancestor opacity");
    if (cmd.kind == PaintCommandKind::text && alpha == 1) {
      out << " | ";
      paint_glyphs(out, cmd.text, cache);
      continue;
    }
    const bool solid = cmd.kind == PaintCommandKind::solid_rect;
    if (!solid && cmd.kind != PaintCommandKind::rounded_rect)
      throw std::runtime_error("unsupported contained paint command");
    const auto& shape = cmd.rounded_rect;
    const auto [p, s] = solid ? cmd.solid_rect.rect : shape.rect;
    const auto radii = solid ? BorderRadii{} : shape.radius;
    const auto radius = radii.top_left;
    if (radius != radii.top_right || radius != radii.bottom_left || radius != radii.bottom_right)
      throw std::runtime_error("asymmetric containment radius");
    if (!s.width || !s.height) continue;
    out << " | " << p.x << ' ' << p.y << ' ' << s.width << ' ' << s.height;
    if (solid || shape.fill_enabled) color(solid ? cmd.solid_rect.color : shape.color);
    else out << " -1 -1 -1";
    out << ' ' << alpha << ' ' << radius;
    if (!solid && shape.border_color) {
      out << ' ' << shape.border_width;
      color(*shape.border_color);
    } else out << " 0 -1 -1 -1";
  }
  return out.str();
}

} // namespace grid_wpt
