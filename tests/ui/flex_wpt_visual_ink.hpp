#pragma once

#include "grid_wpt_glyphs.hpp"
#include "grid_wpt_ahem.hpp"

namespace flex_wpt::visual_detail {

// The reviewed panels have one unbroken word per text item. Use the item's
// actual placed bounds and baseline, and the same font as intrinsic sizing.
struct Run {
  const grid_wpt::AhemBox* node;
  grid_wpt::PaintLabel label;
  bool center, link;

  void draw(cgpui::PaintList& list) const {
    using namespace cgpui;
    const auto rect = node->layout_bounds().value();
    const auto baseline = rect.origin.y + node->grid_baseline(rect.size, {}, false, false).value();
    const auto text = label.measure(label.text);
    const auto size = text.logical_size;
    const auto x = rect.origin.x + (center ? (rect.size.width - size.width) / 2 : 0);
    const auto color = link ? rgb(0, 0, 238) : rgb(0, 0, 0);
    list.fill_text({{x, baseline - text.line_metrics.baseline}, size}, color, label.text, label.font, label.em);
    if (!link) return;
    // Adapter for the unvisited anchor's UA decoration, using each native
    // font's own metrics. Never extend strokes to make neighbouring runs meet.
    const auto& metrics = text.shape_run.font_metrics;
    const auto shift = metrics.underline_position > 0 ? metrics.underline_position : label.em * 0.1f;
    const auto weight = std::max(1.f, std::round(metrics.underline_thickness));
    list.fill_rect({{x, std::round(baseline + shift)}, {size.width, weight}}, color);
  }
};

inline void stream(std::ostream& out, const cgpui::PaintList& list) {
  using namespace cgpui;
  GlyphCache cache;
  // A zero-sized fill has no coverage. A stroked square-corner fill
  // contributes two primitives, background first and border second.
  const auto empty = [](const auto& cmd) {
    const auto size = cmd.solid_rect.rect.size;
    return cmd.kind == PaintCommandKind::solid_rect && (size.width == 0 || size.height == 0);
  };
  auto count = list.commands().size();
  for (const auto& cmd : list.commands()) {
    if (empty(cmd)) --count;
    if (cmd.kind == PaintCommandKind::rounded_rect && cmd.rounded_rect.fill_enabled) ++count;
  }
  out << count;
  for (const auto& cmd : list.commands()) {
    if (cmd.clip_rect) throw std::runtime_error("unexpected visual clip");
    if (empty(cmd)) continue;
    const bool sideways = cmd.kind == PaintCommandKind::text && cmd.metadata == grid_wpt::sideways_text;
    if (!sideways && cmd.metadata != PaintMetadata{}) throw std::runtime_error("unsupported visual transform");
    out << ' ';
    if (cmd.kind == PaintCommandKind::text) {
      grid_wpt::paint_glyphs(out, cmd.text, cache, sideways);
      continue;
    }
    if (cmd.kind == PaintCommandKind::rounded_rect) {
      const auto& s = cmd.rounded_rect;
      const auto& r = s.radius;
      if (!s.border_color || s.border_color->a != 1 || !(s.border_width > 0) ||
          r.top_left || r.top_right || r.bottom_left || r.bottom_right)
        throw std::runtime_error("expected square-corner border stroke");
      if (s.fill_enabled) {
        if (s.color.a != 1) throw std::runtime_error("translucent fill");
        out << "R " << s.rect.origin.x << ' ' << s.rect.origin.y << ' ' << s.rect.size.width
            << ' ' << s.rect.size.height;
        for (float c : {s.color.r, s.color.g, s.color.b}) out << ' ' << std::lround(c * 255);
        out << ' ';
      }
      out << "B " << s.border_width << ' ' << s.rect.origin.x << ' ' << s.rect.origin.y << ' '
          << s.rect.size.width << ' ' << s.rect.size.height;
      for (float c : {s.border_color->r, s.border_color->g, s.border_color->b}) out << ' ' << std::lround(c * 255);
      continue;
    }
    const auto& fill = cmd.solid_rect;
    if (cmd.kind != PaintCommandKind::solid_rect || fill.color.a != 1)
      throw std::runtime_error("unexpected visual paint");
    out << "R " << fill.rect.origin.x << ' ' << fill.rect.origin.y << ' '
        << fill.rect.size.width << ' ' << fill.rect.size.height;
    for (float c : {fill.color.r, fill.color.g, fill.color.b}) out << ' ' << std::lround(c * 255);
  }
}

} // namespace flex_wpt::visual_detail
