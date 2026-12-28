#pragma once

#include "grid_wpt_words.hpp"
#include "cgpui/ui/grid_lanes.hpp"

namespace grid_wpt {

// In a row lane, an orthogonal label's assigned height determines its
// column count. Its block extent then advances the stacking cursor.
inline float lane_vertical_block(const Box& n, float height) {
  if (!n.get("vertical")) throw std::runtime_error("missing vertical label");
  if (n.values.contains("width")) return n.get("width");
  WordLayout text;
  text.wrap(n, height);
  return n.get("line_height") * text.lines;
}

inline cgpui::GridLaneItem vertical_lane_contribution(const Box& n, cgpui::GridPlacement p,
                                                      bool horizontal, float dx, float dy) {
  if (!(n.get("line_height") > 0))
    throw std::runtime_error("unsupported vertical lane run");
  if (horizontal) {
    // An unconstrained orthogonal inline axis shrink-wraps one line.
    if (n.values.contains("min_height") || !n.get("paint_label"))
      throw std::runtime_error("constrained orthogonal inline run");
    const float height = n.get("height", n.get("max_content"));
    const float width = lane_vertical_block(n, height) + dx;
    return {p, width, width, width, height + dy};
  }
  const float low = n.get("height", n.get("min_content")) + dy;
  const float high = n.get("height", n.get("max_content")) + dy;
  const float minimum = n.values.contains("height") ? low : -1.F;
  return {p, low, high, minimum, lane_vertical_block(n, high - dy) + dx};
}

} // namespace grid_wpt
