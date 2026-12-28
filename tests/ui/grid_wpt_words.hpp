#pragma once
#include "grid_wpt_protocol.hpp"
#include "grid_wpt_word_position.hpp"
#include "grid_wpt_ahem_ink.hpp"
#include "cgpui/core/geometry.hpp"

namespace grid_wpt {

// All measurements and paint use the same wrapping decisions.
struct WordLayout {
  int lines = 1;
  float used = 0;
  std::vector<cgpui::Rect> runs;

  void wrap(const Box& box, float width) {
    lines = 1; used = 0; runs.clear();
    const bool glyph = box.values.contains("glyph_r");
    const float em = box.get("space_width"), height = box.get("line_height");
    const float space = box.get("break_all") ? 0 : em;
    if (box.values.contains("block_r")) {
      if (glyph || box.get("vertical") || box.values.contains("word_0"))
        throw std::runtime_error("mixed block and inline paint");
      runs.push_back({{}, {box.get("max_content"), height}});
    }
    if (glyph && (em <= 0 || em != height || !box.values.contains("word_0")))
      throw std::runtime_error("unsupported Ahem glyph metrics");
    for (int i = 0;; ++i) {
      const float word = box.get("word_" + std::to_string(i), -1);
      if (word == -2) { ++lines; used = 0; continue; }
      if (word < 0) break;
      const float end = box.get("inline_end_margin");
      const bool trailing = end && !box.values.contains("word_" + std::to_string(i+1));
      const float advance = word + (trailing ? end : 0);
      if (used && used + space + advance > width) { ++lines; used = 0; }
      if (used) used += space;
      if (!i) used += box.get("first_indent");
      if (glyph || box.get("paint_label")) {
        const float offset = (lines - 1) * height;
        if (box.get("vertical")) runs.push_back({{offset, used}, {height, word}});
        else runs.push_back({{used, offset}, {word, height}});
        if (box.get("ahem_accent")) accent_ink(runs.back(), box, i, word);
        if (box.get("ahem_descender")) descender_ink(runs.back(), box, word);
      }
      used += advance;
    }
  }

  void place(const Box& box, float w, float h) {
    position_words(runs, box, w, h);
  }
};

} // namespace grid_wpt
