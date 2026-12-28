#pragma once

#include "grid_wpt_protocol.hpp"
#include "grid_wpt_rtl_runs.hpp"

namespace grid_wpt {

// Map each wrapped line to the final content box, after Grid alignment.
inline void position_words(std::vector<cgpui::Rect>& runs, const Box& box, float w, float h) {
  const bool vertical = box.get("vertical") != 0;
  if (box.get("rtl_word")) {
    if (runs.size() != 1 || !(box.values.contains("glyph_r") || box.get("paint_label")) || box.get("rtl_lines"))
      throw std::runtime_error("expected a single RTL word");
  }
  if (box.get("rtl_lines") || box.get("rtl_word")) align_rtl_lines(runs, vertical, vertical ? h : w);
  if (box.get("center_digit")) {
    if (runs.size() != 1 || !vertical || !box.get("paint_label"))
      throw std::runtime_error("expected one vertical digit");
    runs.front().origin.y = (h - runs.front().size.height) / 2;
  }
  if (vertical && box.get("vertical_rl"))
    for (auto& r : runs) r.origin.x = w - r.origin.x - r.size.width;
}

} // namespace grid_wpt
