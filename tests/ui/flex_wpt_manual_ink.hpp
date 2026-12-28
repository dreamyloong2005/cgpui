#pragma once

#include "flex_wpt_row_ink.hpp"

namespace flex_wpt::manual_detail {

inline cgpui::Color ink(int color) {
  if (color < 0 || color > 0xffffff) throw std::runtime_error("invalid manual color");
  return cgpui::rgb(color >> 16, (color >> 8) & 255, color & 255);
}

// The hover panels contain non-overlapping, single-word labels. Flex places
// border boxes, so Grid's margin-box label paint would add margins twice.
struct Label {
  const cgpui::Element* item;
  Box box;
  cgpui::Color color;
};

inline std::vector<Label> decorate(std::istream& in, const std::vector<cgpui::Element*>& nodes) {
  using namespace cgpui;
  std::vector<Box> boxes;
  std::vector<Label> labels;
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    int count;
    boxes.push_back(read_box(in, i, i ? 1 : 0, count));
  }
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    int fill, text;
    if (!(in >> fill >> text) || fill < -1) throw std::runtime_error("invalid manual paint");
    auto& b = boxes[i];
    if (fill >= 0) b.style.background_color = ink(fill);
    if (i == 0) {
      if (b.style.border_width.top) b.style.border_color = ink(0);
      dynamic_cast<FlexElement&>(*nodes[i]).set_box_style(b.style);
    } else {
      dynamic_cast<StyledElement&>(*nodes[i]).set_box_style(b.style);
      if (!b.text.values.empty()) labels.push_back({nodes[i], std::move(b), ink(text)});
    }
  }
  return labels;
}

} // namespace flex_wpt::manual_detail
