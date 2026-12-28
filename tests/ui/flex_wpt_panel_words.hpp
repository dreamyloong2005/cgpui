#pragma once

#include "flex_wpt_boxes.hpp"

namespace flex_wpt::panel_detail {

// Uppercase X of the pinned Ahem font is an opaque em square. Reuse the
// native word wrapper with the final CSS content width, not the margin box.
inline void words(cgpui::PaintList& list, const cgpui::Element& node, const Box& item,
                  cgpui::Color fill) {
  auto text = measured_text(item.text);
  text.values["glyph_r"] = fill.r * 255;
  auto box = node.layout_bounds().value();
  const auto& s = item.style;
  const auto left = s.border_width.left + s.padding.left;
  const auto top = s.border_width.top + s.padding.top;
  const auto width = box.size.width - left - s.border_width.right - s.padding.right;
  grid_wpt::WordLayout run;
  run.wrap(text, width);
  if (run.runs.empty()) throw std::runtime_error("missing Ahem words");
  for (auto rect : run.runs) {
    rect.origin.x += box.origin.x + left;
    rect.origin.y += box.origin.y + top;
    list.fill_rect(rect, fill);
  }
}

} // namespace flex_wpt::panel_detail
