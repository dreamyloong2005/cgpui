#pragma once

#include "flex_wpt_paint_box.hpp"
#include "flex_wpt_visual_ink.hpp"

namespace flex_wpt::panel_detail {

// TextInputElement exposes its caret even when no window owns keyboard
// focus. WPT loads these empty controls unfocused. The empty button has a
// single advance-only space for sizing. Neither has visible glyph coverage.
inline void idle_form_ink(std::ostream& out, const cgpui::PaintList& page, int editors, int buttons) {
  using namespace cgpui;
  if (!editors && !buttons) return visual_detail::stream(out, page);
  std::ostringstream visible;
  visible << std::setprecision(9);
  int count = 0;
  GlyphCache cache;
  const auto stroke = [&](std::string_view tag, Rect r, Color c) {
    if (!r.size.width || !r.size.height) return;
    const auto rgb = box_rgb(c);
    visible << ' ' << tag << ' ' << r.origin.x << ' ' << r.origin.y << ' ' << r.size.width
            << ' ' << r.size.height << ' ' << (rgb >> 16) << ' ' << ((rgb >> 8) & 255) << ' ' << (rgb & 255);
    ++count;
  };
  out << "idle " << editors << ' ' << buttons << ' ';
  for (const auto& cmd : page.commands()) {
    if (cmd.clip_rect || cmd.clip_stack.truncated || cmd.metadata != PaintMetadata{})
      throw std::runtime_error("unexpected form clip");
    if (cmd.kind == PaintCommandKind::text_caret) {
      if (cmd.text_caret.byte_offset || --editors < 0) throw std::runtime_error("unexpected active caret");
    } else if (cmd.kind == PaintCommandKind::text && cmd.text.content == " ") {
      if (--buttons < 0) throw std::runtime_error("unexpected space");
    } else if (cmd.kind == PaintCommandKind::text) {
      visible << ' ';
      grid_wpt::paint_glyphs(visible, cmd.text, cache);
      ++count;
    } else if (cmd.kind == PaintCommandKind::solid_rect) {
      stroke("R", cmd.solid_rect.rect, cmd.solid_rect.color);
    } else if (cmd.kind == PaintCommandKind::rounded_rect && cmd.rounded_rect.border_color &&
               !cmd.rounded_rect.fill_enabled) {
      const auto& edge = cmd.rounded_rect;
      const auto& r = edge.radius;
      if (r.top_left || r.top_right || r.bottom_left || r.bottom_right)
        throw std::runtime_error("unexpected rounded legend");
      stroke("B " + std::to_string(edge.border_width), edge.rect, *edge.border_color);
    } else throw std::runtime_error("unexpected idle form command");
  }
  if (editors || buttons) throw std::runtime_error("missing native form commands");
  out << count << visible.str();
}

} // namespace flex_wpt::panel_detail
