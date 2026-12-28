#pragma once

#include "grid_wpt_protocol.hpp"
#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/paint.hpp"

#include <cmath>
#include <iomanip>
#include <limits>

namespace grid_wpt {

// A reflow and a fresh document must emit identical native drawing commands,
// including the text ink, not just matching background rectangles. Reject
// unsupported commands rather than silently dropping layers or decorations.
inline std::string table_paint(const cgpui::GridElement& root) {
  using namespace cgpui;
  PaintList list;
  root.paint(list);
  std::ostringstream out;
  out << std::setprecision(std::numeric_limits<float>::max_digits10);
  const auto box = [&](char kind, Rect bounds, Color color) {
    const auto [p, s] = bounds;
    if (color.a != 1 || !(s.width > 0 && s.height > 0))
      throw std::runtime_error("missing or translucent table paint");
    out << ';' << kind << ' ' << p.x << ' ' << p.y << ' ' << s.width << ' ' << s.height
        << ' ' << color.r << ' ' << color.g << ' ' << color.b;
  };
  for (const auto& cmd : list.commands()) {
    if (cmd.clip_rect || cmd.clip_stack.full_depth || cmd.metadata != PaintMetadata{} ||
        cmd.composition_stack.truncated)
      throw std::runtime_error("unexpected table clip or composition");
    for (const auto& m : cmd.composition_stack.entries)
      if (m != PaintMetadata{}) throw std::runtime_error("transformed table paint");
    if (cmd.kind == PaintCommandKind::solid_rect) {
      box('R', cmd.solid_rect.rect, cmd.solid_rect.color);
      continue;
    }
    if (cmd.kind != PaintCommandKind::text) throw std::runtime_error("unsupported table layer");
    const auto& t = cmd.text;
    if (t.lines.size() != 1 || t.glyphs.empty() || t.content.empty() ||
        t.byte_length != t.content.size() || t.scale.value != 1 ||
        t.font.style != FontStyle::normal || !t.rich_text_runs.empty() ||
        !t.rich_text_inline_images.empty())
      throw std::runtime_error("expected a single plain text line");
    box('T', t.bounds, t.color);
    out << ' ' << encode(t.content) << ' ' << encode(t.font.family) << ' ' << t.font_size
        << ' ' << t.font.weight << ' ' << t.glyphs.size();
    for (const auto& g : t.glyphs) {
      const auto& k = g.key;
      out << ' ' << k.glyph_id << ' ' << k.byte_offset << ' ' << k.byte_length
          << ' ' << g.device_origin.x << ' ' << g.device_origin.y << ' ' << g.device_advance
          << ' ' << g.device_baseline << ' ' << static_cast<int>(k.subpixel_x)
          << ' ' << k.synthetic_bold << ' ' << k.synthetic_oblique
          << ' ' << k.font_face_index << ' ' << encode(k.font_face_path);
    }
  }
  return out.str();
}

} // namespace grid_wpt
