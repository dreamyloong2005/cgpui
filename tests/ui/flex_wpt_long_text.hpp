#pragma once

#include "grid_wpt_glyph_label.hpp"
#include "cgpui/ui/grid_text.hpp"
#include <limits>

namespace flex_wpt {

// Max-content must also accommodate advances accumulated one word at a time.
inline void fit_words(grid_wpt::Box& run) {
  grid_wpt::WordLayout line;
  line.wrap(run, std::numeric_limits<float>::infinity());
  run.values["max_content"] = std::max(run.get("max_content"), line.used);
}

// Long unbroken labels need a single run to retain kerning and ligatures.
inline void measure_label(grid_wpt::Box& run) {
  for (int i = 0; run.values.contains("text_family_" + std::to_string(i)); ++i) {
    const auto c = run.get("text_family_" + std::to_string(i));
    if (c < 32 || c > 126 || c != std::floor(c)) throw std::runtime_error("invalid font family");
    run.default_family.push_back(static_cast<char>(c));
  }
  if (run.values.contains("text_trailing_space")) {
    std::string text = grid_wpt::PaintLabel(run).text;
    if (run.get("text_trailing_space")) text += ' ';
    for (std::size_t i = 0; i < text.size(); ++i) run.values.erase("text_char_" + std::to_string(i));
    text = cgpui::grid_anonymous_text(text);
    for (std::size_t i = 0; i < text.size(); ++i) run.values["text_char_" + std::to_string(i)] = text[i];
  }
  if (!run.values.contains("text_char_128")) {
    if (run.values.contains("text_char_64")) run.values["visible_words"] = 128;
    return grid_wpt::measure_paint_label(run);
  }
  std::string word;
  for (int i = 0; run.values.contains("text_char_" + std::to_string(i)); ++i) {
    const auto ch = run.get("text_char_" + std::to_string(i));
    if (ch < 33 || ch > 126 || ch != std::floor(ch) || i >= 1024) throw std::runtime_error("invalid unbroken label");
    word.push_back(static_cast<char>(ch));
    if (i > 0) run.values.erase("text_char_" + std::to_string(i));
  }
  const grid_wpt::PaintLabel face(run);
  const auto metrics = face.measure(word);
  run.values.try_emplace("line_height", metrics.logical_size.height);
  run.values["alphabetic_shift"] = metrics.line_metrics.baseline - metrics.line_metrics.line_height / 2;
  run.values["space_width"] = face.measure(" ").logical_size.width;
  run.values["word_0"] = run.values["min_content"] = run.values["max_content"] = metrics.logical_size.width;
}

} // namespace flex_wpt
