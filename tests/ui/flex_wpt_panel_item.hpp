#pragma once

#include "flex_wpt_boxes.hpp"
#include "grid_wpt_ahem.hpp"

namespace flex_wpt::panel_detail {

inline std::optional<cgpui::Color> color(std::istream& in) {
  int n;
  if (!(in >> n) || n < -1 || n > 0xffffff) throw std::runtime_error("invalid panel color");
  if (n < 0) return {};
  return cgpui::rgb(n >> 16, (n >> 8) & 255, n & 255);
}

inline cgpui::AnyElement panel_item(const Box& b, std::string_view mode, int count,
                                    std::optional<cgpui::Color> ink) {
  if (b.text.values.empty()) {
    if (ink) throw std::runtime_error("text color without text");
    return std::make_unique<cgpui::StyledElement>(b.style);
  }
  auto text = measured_text(b.text);
  if (mode == "gap") {
    if (!ink || !text.get("text_em")) throw std::runtime_error("invalid gap label");
    // Preserve the words and the line breaks of the native measurement.
    text.values["paint_label"] = 1;
    text.values["rtl_lines"] = b.css.rtl;
    text.values["ink_r"] = std::lround(255 * ink->r);
    text.values["ink_g"] = std::lround(255 * ink->g);
    text.values["ink_b"] = std::lround(255 * ink->b);
  } else if (mode != "tiles" && mode != "formatted" && (mode == "labels" ? ink.has_value() : !ink || count != 1)) {
    throw std::runtime_error("invalid panel ink");
  }
  return std::make_unique<grid_wpt::AhemBox>(std::move(text), b.style);
}

} // namespace flex_wpt::panel_detail
