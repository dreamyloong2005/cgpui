#pragma once

#include "cgpui/ui/paint.hpp"

#include <cmath>
#include <sstream>

namespace flex_wpt::manual_detail {

struct PageFont {
  std::string face;
  float em;

  // UA headings and short, left-aligned runs in these paged documents.
  float draw(cgpui::PaintList& list, const std::string& text, cgpui::Point pos,
             float width, float scale = 1, bool bold = false) const {
    using namespace cgpui;
    if (text.empty()) return 0;
    FontDescriptor font;
    font.family = face;
    if (bold) font.weight = font_weight_bold;
    const auto size = scale * em;
    const auto space = measure_text(" ", font, size).logical_size;
    std::istringstream input(text);
    std::string word;
    float x = 0, top = 0;
    while (input >> word) {
      const auto run = measure_text(word, font, size).logical_size;
      if (run.width > width) throw std::runtime_error("unexpected oversized page label");
      if (x && x + space.width + run.width > width) {
        x = 0;
        top += space.height;
      }
      if (x) x += space.width;
      list.fill_text({{pos.x+x, pos.y+top}, run}, rgb(0,0,0), word, font, size);
      x += run.width;
    }
    return std::ceil(top + space.height);
  }
};

} // namespace flex_wpt::manual_detail
