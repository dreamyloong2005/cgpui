#pragma once
#include "grid_wpt_images.hpp"
#include "grid_wpt_glyphs.hpp"
#include "grid_wpt_content_fill.hpp"
#include "grid_wpt_clip.hpp"

#include <cmath>
#include <locale>
#include <iomanip>
#include <utility>
#include <sstream>
#include <stdexcept>
#include <string>
namespace grid_wpt {
inline std::string paint_commands(const cgpui::PaintList& list, const Images& images) {
  using namespace cgpui;
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << std::setprecision(9);
  const auto channel = [](float c) {
    if (!(0 <= c && c <= 1)) throw std::runtime_error("invalid color channel");
    return std::lround(c * 255);
  };
  bool first = true;
  GlyphCache cache;
  const auto emit = [&](Rect box, Color color) {
    const auto [x, y] = box.origin;
    const auto [w, h] = box.size;
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(w) || !std::isfinite(h) ||
        w < 0 || h < 0) throw std::runtime_error("invalid native paint bounds");
    if (color.a != 1) throw std::runtime_error("non-opaque color");
    if (!w || !h) return;
    if (!first) out << ' ';
    first = false;
    out << x << ' ' << y << ' ' << w << ' ' << h << ' '
        << channel(color.r) << ' ' << channel(color.g) << ' ' << channel(color.b);
  };
  for (const auto& cmd : list.commands()) {
    check_clip(cmd, images);
    const bool sideways = cmd.kind == PaintCommandKind::text && cmd.metadata == sideways_text;
    if ((!sideways && cmd.metadata != PaintMetadata{}) || cmd.composition_stack.truncated)
      throw std::runtime_error("unsupported paint composition");
    for (const auto& m : cmd.composition_stack.entries)
      if (m != PaintMetadata{} && !(sideways && m == sideways_text))
        throw std::runtime_error("transformed or translucent paint");
    if (cmd.kind == PaintCommandKind::text) {
      if (!std::exchange(first, false)) out << ' ';
      paint_glyphs(out, cmd.text, cache, sideways, cmd.clip_rect);
      continue;
    }
    if (cmd.kind == PaintCommandKind::solid_rect) {
      emit(clipped_fill(cmd), cmd.solid_rect.color);
      continue;
    }
    if (cmd.kind == PaintCommandKind::image) {
      if (const auto color = images.color(cmd.image)) {
          if (color->a) emit(cmd.image.bounds, *color);
      } else {
        // Unscaled opaque source, with a tag outside the valid RGB range.
        // Report the native command in paint order, not a substitute color.
        const auto& a = cmd.image.asset;
        const auto& [p, s] = cmd.image.bounds;
        if (s.width != a.pixel_width || s.height != a.pixel_height ||
            !std::isfinite(p.x) || !std::isfinite(p.y))
          throw std::runtime_error("scaled or invalid image paint");
        if (!first) out << ' ';
        first = false;
        out << p.x << ' ' << p.y << ' ' << s.width << ' ' << s.height << " -1 " << a.id.value << " 0";
      }
      continue;
    }
    if (cmd.kind != PaintCommandKind::rounded_rect)
      throw std::runtime_error("non-rectangle paint command");
    // Uniform strokes produce a rounded-rect command even with square corners.
    const auto& r = cmd.rounded_rect;
    const auto& radius = r.radius;
    if (radius.top_left || radius.top_right || radius.bottom_right || radius.bottom_left)
      throw std::runtime_error("rounded corners");
    if (r.fill_enabled) emit(clipped_fill(cmd, r.rect), r.color);
    if (!r.border_color) continue;
    const auto [x, y] = r.rect.origin;
    const auto [w, h] = r.rect.size;
    const float b = r.border_width;
    if (!(b > 0 && b * 2 <= w && b * 2 <= h)) throw std::runtime_error("invalid solid border");
    emit(clipped_fill(cmd, {{x, y}, {w, b}}), *r.border_color);
    emit(clipped_fill(cmd, {{x + w - b, y + b}, {b, h - 2 * b}}), *r.border_color);
    emit(clipped_fill(cmd, {{x, y + h - b}, {w, b}}), *r.border_color);
    emit(clipped_fill(cmd, {{x, y + b}, {b, h - 2 * b}}), *r.border_color);
  }
  return out.str();
}

inline std::string paint(const cgpui::GridElement& grid, const Images& images = {}, const Box* root = nullptr) {
  cgpui::PaintList list;
  if (root) content_fill(list, grid, *root);
  grid.paint(list);
  return paint_commands(list, images);
}
} // namespace grid_wpt
