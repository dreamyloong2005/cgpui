#pragma once

#include "flex_wpt_panel_words.hpp"
#include "grid_wpt_ahem.hpp"

namespace flex_wpt::panel_detail {

struct FormattedLabel {
  cgpui::Color ink;
  bool centered;

  static FormattedLabel read(std::istream& in, std::optional<cgpui::Color> color, const Box& b) {
    bool center;
    if (!(in >> center) || !color || b.text.values.empty() || (center && !b.text.get("text_em")))
      throw std::runtime_error("invalid formatted item");
    return {*color, center};
  }

  void draw(cgpui::PaintList& list, const cgpui::Element& node, const Box& b) const {
    if (!b.text.get("text_em")) {
      // Lowercase 'a' and 'X' share the same full-em Ahem outline.
      words(list, node, b, ink);
      return;
    }
    const auto text = measured_text(b.text);
    if (text.values.contains("word_1")) throw std::runtime_error("expected a single formatted word");
    const grid_wpt::PaintLabel face(text);
    const auto label = face.measure(face.text);
    const auto [origin, size] = node.layout_bounds().value();
    const auto space = size.width - label.logical_size.width;
    const auto& child = dynamic_cast<const grid_wpt::AhemBox&>(node);
    const auto baseline = child.grid_baseline(size, {}, false, false).value();
    const auto x = centered ? space / 2 : b.css.rtl ? space : 0;
    const auto y = centered ? (size.height - label.logical_size.height) / 2
                            : baseline - b.style.margin.top - label.line_metrics.baseline;
    list.fill_text({{origin.x + x, origin.y + y}, label.logical_size}, ink, face.text, face.font, face.em);
  }
};

} // namespace flex_wpt::panel_detail
