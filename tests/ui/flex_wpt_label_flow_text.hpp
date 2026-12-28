#pragma once

#include "flex_wpt_panel_words.hpp"
#include "grid_wpt_glyph_label.hpp"

namespace flex_wpt::panel_detail {

// Atomic labels are separated by the panel's margins. Lay out the words
// inside the *placed border box*, not the margin box used during sizing.
inline void flow_words(cgpui::PaintList& list, const cgpui::Element& node, const Box& b,
                       cgpui::Color ink, bool center) {
  if (!b.text.get("text_em")) {
    if (center) throw std::runtime_error("unsupported centered Ahem");
    return words(list, node, b, ink);
  }
  auto text = measured_text(b.text);
  text.values["paint_label"] = 1;
  text.values["ink_r"] = std::lround(255 * ink.r);
  text.values["ink_g"] = std::lround(255 * ink.g);
  text.values["ink_b"] = std::lround(255 * ink.b);
  const auto rect = node.layout_bounds().value();
  const auto size = rect.size;
  grid_wpt::WordLayout runs;
  runs.wrap(text, text.get("vertical") ? size.height : size.width);
  runs.place(text, size.width, size.height);
  if (center) {
    if (runs.runs.size() != 1 || text.get("vertical"))
      throw std::runtime_error("invalid centered run");
    auto& run = runs.runs.front();
    run.origin.x = (size.width - run.size.width) / 2;
  }
  grid_wpt::draw_label(list, text, runs, {}, rect.origin);
}

} // namespace flex_wpt::panel_detail
