#pragma once

#include "grid_wpt_words.hpp"
#include "grid_wpt_sideways.hpp"
#include "cgpui/renderer/text/text_measurement.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/style.hpp"

#include <algorithm>
#include <cmath>

namespace grid_wpt {
// Use the same native face and size for intrinsic measurements and glyphs.
struct PaintLabel {
  std::string text;
  cgpui::FontDescriptor font;
  float em;

  explicit PaintLabel(const Box& b) : em(b.get("text_em")) {
    for (int i = 0; b.values.contains("text_char_" + std::to_string(i)); ++i) {
      const float c = b.get("text_char_" + std::to_string(i));
      if (c < 32 || c > 126 || c != std::floor(c) || i >= (b.values.contains("visible_words") ? 128 : 64))
        throw std::runtime_error("invalid native label character");
      text += static_cast<char>(c);
    }
    if (!b.default_family.empty()) font.family = b.default_family;
    if (b.get("monospace")) font.family = "monospace";
    if (b.get("courier")) font.family = "Courier New";
    if (b.get("sans_serif")) font.family = "sans-serif";
    if (b.get("italic")) font.style = cgpui::FontStyle::italic;
    if (b.get("label_bold")) font.weight = cgpui::font_weight_bold;
    if (text.empty() || !(em > 0 && em <= 128))
      throw std::runtime_error("invalid native label");
  }

  cgpui::TextMeasurement measure(const std::string& run) const { return cgpui::measure_text(run, font, em); }
};

inline bool is_label(const Box& b) { return b.get("paint_label") || b.values.contains("glyph_r"); }

inline void measure_paint_label(Box& b) {
  const PaintLabel label(b);
  const auto full = label.measure(label.text);
  // A reference flex line is equivalent to its Grid tracks only without shrink.
  if (b.values.contains("flex_available_width") && full.logical_size.width > b.get("flex_available_width"))
    throw std::runtime_error("native label would shrink the flex reference line");
  b.values["max_content"] = full.logical_size.width + b.get("first_indent");
  b.values.try_emplace("line_height", full.logical_size.height);
  // Match the native run centered in the CSS line box by draw_label.
  b.values["alphabetic_shift"] = full.line_metrics.baseline - full.line_metrics.line_height / 2;
  b.values["space_width"] = label.measure(" ").logical_size.width;
  std::istringstream words(label.text);
  std::string word;
  for (int i = 0; words >> word; ++i) {
    const float w = label.measure(word).logical_size.width;
    b.values["word_" + std::to_string(i)] = w;
    b.values["min_content"] = std::max(w + (i ? 0 : b.get("first_indent")), b.get("min_content"));
  }
}

inline void draw_label(cgpui::PaintList& list, const Box& b, const WordLayout& words,
                       const cgpui::Style& style, cgpui::Point origin) {
  using namespace cgpui;
  const PaintLabel label(b);
  const auto ink = rgb(static_cast<int>(b.get("ink_r")), static_cast<int>(b.get("ink_g")),
                       static_cast<int>(b.get("ink_b")));
  origin.x += style.margin.left + style.padding.left;
  origin.y += style.margin.top + style.padding.top;
  std::istringstream stream(label.text);
  std::string word;
  int index = 0;
  for (const auto& run : words.runs) {
    if (!(stream >> word)) throw std::runtime_error("unexpected native word placement");
    if (index++ >= b.get("visible_words", 128)) continue; // Hidden suffix still participates in wrapping.
    const auto natural = label.measure(word).logical_size;
    if (b.get("vertical")) {
      // Inverse transform of the top-right corner. Shape in horizontal
      // device space so subpixel pen placement follows the inline axis.
      const float right = origin.x + run.origin.x + (run.size.width + natural.height) / 2;
      list.push_metadata(sideways_text);
      list.fill_text({{origin.y + run.origin.y, -right}, natural}, ink, word, label.font, label.em);
      list.pop_metadata();
      continue;
    }
    // Center the normal line box in the CSS line-height. Do not wrap or
    // clip an unbreakable word at the edge of a narrow Grid item.
    const Point p{origin.x + run.origin.x,
                  origin.y + run.origin.y + (run.size.height - natural.height) / 2};
    list.fill_text({p, natural}, ink, word, label.font, label.em);
  }
  if (stream >> word) throw std::runtime_error("missing native label paint");
}

} // namespace grid_wpt
