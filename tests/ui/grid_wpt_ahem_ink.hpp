#pragma once

#include "grid_wpt_protocol.hpp"
#include "cgpui/core/geometry.hpp"

namespace grid_wpt {

// Ahem U+00C9 has the full advance but spans y=[0,800] of the 1000
// font units. Clockwise sideways text leaves the uninked fifth on the
// left; place_columns already right-aligns the ink for vertical-rl.
inline void accent_ink(cgpui::Rect& ink, const Box& box, int i, float word) {
  const auto em = box.get("space_width");
  const float count = box.get("ahem_accent");
  if (!box.values.contains("glyph_r") || i || count < 1 || count > 64 ||
      count != static_cast<int>(count) || word != count * em)
    throw std::runtime_error("expected a contiguous run of Ahem accents");
  if (!box.get("vertical")) ink.size.height = .8F * em;
  else {
    ink.size.width = .8F * em;
    if (!box.get("vertical_rl")) ink.origin.x += .2F * em;
  }
}

// Ahem U+0070 occupies y=[-200,0] of 1000 units. Keep the advance,
// changing only the painted descent. In vertical-rl WordLayout::place
// subsequently mirrors the block position of the run.
inline void descender_ink(cgpui::Rect& ink, const Box& box, float word) {
  const auto em = box.get("space_width");
  if (!box.values.contains("glyph_r") || word != em || box.get("ahem_accent"))
    throw std::runtime_error("expected an isolated Ahem descender");
  if (box.get("vertical")) {
    ink.size.width = .2F * em;
    if (box.get("vertical_rl")) ink.origin.x += .8F * em;
  } else {
    ink.size.height = .2F * em;
    ink.origin.y += .8F * em;
  }
}

} // namespace grid_wpt
