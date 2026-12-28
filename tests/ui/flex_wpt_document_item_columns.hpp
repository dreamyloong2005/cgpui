#pragma once

#include "flex_wpt_panel_item.hpp"

namespace flex_wpt::panel_detail {

// balanced_label replaces the words with block metrics for sizing. Keep the
// authored run for paint and flow it down the measured columns, not across.
inline void column_words(cgpui::PaintList& list, grid_wpt::Box run, cgpui::Rect bounds, bool rule) {
  using namespace cgpui;
  const auto gap = run.get("text_column_gap");
  const auto width = (bounds.size.width - gap) / 2;
  if (run.get("text_column_count") != 2 || width <= 0 || gap <= 0)
    throw std::runtime_error("invalid multicolumn item");
  run.values.erase("text_column_count");
  const bool label = run.get("text_em") != 0;
  run.values[label ? "paint_label" : "glyph_r"] = label ? 1.f : 0.f;
  run = measured_text(std::move(run));
  const auto line = run.get("line_height");
  grid_wpt::WordLayout layout;
  layout.wrap(run, width);
  const auto rows = std::round(bounds.size.height / line);
  if (!(rows >= 1 && rows < layout.lines && layout.lines <= 2*rows &&
        std::abs(bounds.size.height - rows*line) < .001f))
    throw std::runtime_error("incomplete balanced text paint");
  const auto [origin, size] = bounds;
  if (rule)
    list.fill_rect({{origin.x + width, origin.y}, {gap, size.height}}, rgb(0, 255, 0));
  for (auto& item : layout.runs) {
    if (std::round(item.origin.y / line) >= rows) {
      item.origin.x += width + gap;
      item.origin.y -= size.height;
    }
    if (!label) {
      item.origin.x += origin.x;
      item.origin.y += origin.y;
      list.fill_rect(item, rgb(0, 0, 0));
    }
  }
  if (label) grid_wpt::draw_label(list, run, layout, {}, origin);
}

} // namespace flex_wpt::panel_detail
