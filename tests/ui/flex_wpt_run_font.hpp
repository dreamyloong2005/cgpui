#pragma once

#include "flex_wpt_fields.hpp"
#include "cgpui/ui/element_text_nodes.hpp"

namespace flex_wpt {

inline std::string ascii_run(const grid_wpt::Box& text, const std::string& prefix) {
  std::string value;
  const int limit = prefix == "text_char_" ? 128 : 64;
  for (int i = 0; text.values.contains(prefix + std::to_string(i)); ++i) {
    const auto c = text.get(prefix + std::to_string(i));
    if (i >= limit || c < 32 || c > 126 || c != std::floor(c)) throw std::runtime_error("invalid native text");
    value += static_cast<char>(c);
  }
  return value;
}

inline cgpui::FontDescriptor run_font(const grid_wpt::Box& text) {
  cgpui::FontDescriptor font;
  font.family = ascii_run(text, "text_family_");
  if (text.get("sans_serif")) font.family = "sans-serif";
  if (text.get("monospace")) font.family = "monospace";
  if (text.get("courier")) font.family = "Courier New";
  if (text.get("label_bold")) font.weight = cgpui::font_weight_bold;
  return font;
}

inline void inherit_run_font(cgpui::FlexElement* owner, const grid_wpt::Box& text) {
  const auto em = text.get("text_em");
  if (!owner || !(em > 0 && em <= 256)) throw std::runtime_error("invalid anonymous run font or parent");
  owner->set_box_style(owner->box_style().with_font(run_font(text)).with_font_size(em));
}

inline void update_run(cgpui::FlexElement* owner, cgpui::Element& node, const grid_wpt::Box& text) {
  if (dynamic_cast<cgpui::LabelElement&>(node).text() != ascii_run(text, "text_char_"))
    throw std::runtime_error("changed anonymous text");
  inherit_run_font(owner, text);
}

} // namespace flex_wpt
