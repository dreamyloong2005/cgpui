#pragma once

#include "flex_wpt_visual_ink.hpp"

namespace flex_wpt {

// Export both the real scissor and uncut atlas coverage: entire runs can
// be outside the clip, but they still must be present and shaped correctly.
inline void stack_ink(std::ostream& out, const cgpui::PaintList& list, bool clipped) {
  using namespace cgpui;
  out << '|';
  if (!clipped) return visual_detail::stream(out, list);
  out << list.commands().size();
  GlyphCache cache;
  for (const auto& cmd : list.commands()) {
    if (cmd.kind != PaintCommandKind::text || !cmd.clip_rect || cmd.metadata != PaintMetadata{} ||
        cmd.clip_stack.truncated)
      throw std::runtime_error("invalid clipped stack text");
    const auto view = resolve_clip_stack_scissor({800, 600}, cmd.clip_rect, cmd.clip_stack);
    if (!view.visible) throw std::runtime_error("empty stack scissor");
    const auto& s = view.scissor;
    out << " C " << s.x << ' ' << s.y << ' ' << s.width << ' ' << s.height << ' ';
    grid_wpt::paint_glyphs(out, cmd.text, cache);
  }
}

} // namespace flex_wpt
