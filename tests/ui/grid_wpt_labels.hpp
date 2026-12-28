#pragma once

#include "grid_wpt_style.hpp"
#include "grid_wpt_lane_line.hpp"
#include "cgpui/renderer/text/text_measurement.hpp"
#include "cgpui/ui/element_text_nodes.hpp"
#include <algorithm>
#include <cmath>

namespace grid_wpt {
// Only text and computed font size cross the wire, never browser geometry.
inline cgpui::AnyElement measured_label(const Request& r, Box box) {
  using namespace cgpui;
  if (r.kind == "reftest" && box.get("paint_label")) {
    if (box.get("break_after")) return std::make_unique<LaneLine>(box);
    measure_paint_label(box);
    return std::make_unique<AhemBox>(box, style_for(box));
  }
  const float em = box.get("text_em");
  if (r.kind == "reftest" && box.get("text_char_0") == 160 && !box.values.contains("text_char_1") &&
      em > 0 && em <= 128 && !box.values.contains("child_count") && !box.get("monospace")) {
    const auto size = measure_text("\xC2\xA0", {.family=box.default_family}, em).logical_size;
    box.values["max_content"] = box.values["min_content"] = size.width;
    box.values["line_height"] = size.height;
    return std::make_unique<AhemBox>(box, style_for(box));
  }
  if ((r.kind != "geometry" && r.kind != "crash") || !(em > 0) || box.values.contains("child_count") ||
      box.values.contains("max_content") || box.values.contains("word_0"))
    throw std::runtime_error("unsupported measured Grid label");
  std::string text;
  for (int i = 0; box.values.contains("text_char_" + std::to_string(i)); ++i) {
    const auto c = box.get("text_char_" + std::to_string(i));
    if (i >= 48 || c < 0 || c > 126 || c != std::floor(c))
      throw std::runtime_error("invalid native label character");
    text += static_cast<char>(c);
  }
  auto style = style_for(box).with_font_size(em);
  if (!box.get("vertical")) return std::make_unique<LabelElement>(text, style);

  // Center native font metrics in each CSS line, not Ahem's 80% ascent.
  std::istringstream lines(text);
  std::string word;
  int index = 0;
  while (std::getline(lines, word, '\0')) {
    if (word.empty()) throw std::runtime_error("empty vertical text run");
    if (index) box.values["word_" + std::to_string(index++)] = -2;
    const auto run = measure_text(word, {}, em);
    const auto w = run.logical_size.width;
    box.values["alphabetic_shift"] = run.line_metrics.baseline - run.line_metrics.line_height / 2;
    box.values["word_" + std::to_string(index++)] = w;
    box.values["max_content"] = std::max(box.get("max_content"), w);
  }
  if (index < 3 || !(box.get("line_height") > 0))
    throw std::runtime_error("expected hard vertical text lines");
  box.values["space_width"] = measure_text(" ", {}, em).logical_size.width;
  box.values["min_content"] = box.get("max_content");
  return std::make_unique<AhemBox>(std::move(box), style);
}
} // namespace grid_wpt
