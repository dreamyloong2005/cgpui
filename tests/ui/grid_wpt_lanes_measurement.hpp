#pragma once

#include "grid_wpt_lanes.hpp"
#include "grid_wpt_lane_vertical.hpp"
#include "grid_wpt_words.hpp"
#include "cgpui/renderer/text/text_measurement.hpp"

namespace grid_wpt {

// Geometry-only default-font labels: use native font advances;
// browser glyph sizes are never read. Paint still requires Ahem.
inline void measure_lane_label(Box& n) {
  using namespace cgpui;
  std::string label;
  for (int i = 0; n.values.contains("label_" + std::to_string(i)); ++i)
    label += static_cast<char>(n.get("label_" + std::to_string(i)));
  const auto text = measure_text(label);
  n.values["max_content"] = text.logical_size.width;
  n.values["line_height"] = text.logical_size.height;
  n.values["space_width"] = measure_text(" ").logical_size.width;
  std::istringstream words(label);
  std::string word;
  for (int i = 0; words >> word; ++i) {
    const float w = measure_text(word).logical_size.width;
    n.values["word_" + std::to_string(i)] = w;
    n.values["min_content"] = std::max(w, n.get("min_content"));
  }
}

// Non-root decorations already include borders in the padding fields.
// The outer contribution includes margins, unlike the observed CSS width.
inline float lane_dx(const Box& n) {
  return n.get("padding_left") + n.get("padding_right") + n.get("margin_left") + n.get("margin_right");
}

inline float lane_dy(const Box& n) {
  return n.get("padding_top") + n.get("padding_bottom") + n.get("margin_top") + n.get("margin_bottom");
}

inline float lane_block(const Box& n, float width) {
  if (n.values.contains("height")) return std::max(n.get("min_height"), n.get("height") + lane_dy(n));
  WordLayout text;
  text.wrap(n, n.get("width", std::max(0.F, width - lane_dx(n))));
  return std::max(n.get("min_height"), text.lines * n.get("line_height") + lane_dy(n));
}

inline cgpui::GridLaneItem lane_contribution(const Box& b, const Box& n,
                                             cgpui::GridPlacement p, bool horizontal) {
  if (n.get("vertical"))
    return vertical_lane_contribution(n, p, horizontal, lane_dx(n), lane_dy(n));
  // Cyclic percentages behave as auto for intrinsic sizing. The row
  // contribution can depend on wrapping at the final stacking-axis width.
  const float low = std::max(n.get("min_width"), n.get("width", n.get("min_content")) + lane_dx(n));
  const float high = std::max(n.get("min_width"), n.get("width", n.get("max_content")) + lane_dx(n));
  const float width = std::clamp(b.get("width", high), low, high);
  const float block = lane_block(n, width);
  const float preferred = horizontal ? low : block;
  const float minimum = n.values.contains(horizontal ? "width" : "height") ? preferred :
      n.get(horizontal ? "min_width" : "min_height", n.values.contains("max_content") ? -1.F : preferred);
  return {p, preferred, horizontal ? high : block, minimum, horizontal ? block : width};
}

inline cgpui::GridLaneItem lane_image_contribution(const Box& n, cgpui::GridPlacement p,
                                                   const std::string& axis, bool horizontal) {
  if (n.get(axis + "_percent") != 100 || !n.values.contains("image_r"))
    throw std::runtime_error("expected an opaque lane bitmap filling its track");
  // A cyclic percentage contributes zero to min-content, natural size to max-content.
  const float min = n.get("min_" + axis);
  return {p, min, std::max(min, n.get("image_" + axis)), min,
          n.get(horizontal ? "image_height" : "image_width")};
}

} // namespace grid_wpt
