#pragma once

#include "grid_wpt_lane_position.hpp"

namespace grid_wpt {

inline void lane_position_label(Box& n) {
  measure_paint_label(n);
  if (!n.get("vertical")) {
    const PaintLabel label(n);
    const auto line = label.measure(label.text).line_metrics;
    n.values["baseline_y"] = line.baseline + (n.get("line_height") - line.line_height) / 2;
  }
  if (const auto lines = n.get("forced_lines")) {
    if (!n.get("absolute") || !n.get("monospace") || !(lines >= 1 && lines <= 8) ||
        n.get("max_content") > n.get("line_limit"))
      throw std::runtime_error("unexpected wrap in positioned monospace label");
    n.values["line_height"] *= lines;
  }
}

// Native containers with matched static ink: compare all layout boxes
// including overflowing labels or UA-drawn decorations. These cases have
// no independently positioned children or external containing blocks.
inline std::string lane_track_host(const Request& r, cgpui::GridElement& root) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  if ((r.context.profile == GridCssProfile::lanes) != bool(b.get("native_lane_frame")))
    throw std::runtime_error("unexpected native positioned grid profile");
  (void)root.layout_grid({});
  if (r.to == "resize-first") {
    auto* first = dynamic_cast<StyledElement*>(root.child());
    if (root.children().size() != 2 || !first || b.get("next_width") <= 0 || b.get("next_height") <= 0)
      throw std::runtime_error("invalid grid track mutation");
    const auto before = lane_position_bounds(root);
    first->set_inline_style({.preferred_size=Size{b.get("next_width"), b.get("next_height")}});
    (void)root.layout_grid({});
    if (lane_position_bounds(root) == before) throw std::runtime_error("missing lane item relayout");
  } else if (r.to == "flex-grow") {
    if (root.children().size() != 1 || b.get("width") <= 0 || b.get("flex_minimum") <= 0)
      throw std::runtime_error("invalid single-child column flex host");
    // One flex:1 item in an auto-height column: its 0% basis resolves to
    // content, then all positive free space belongs to the only child.
    const auto content = root.layout_bounds().value().size.height;
    const Size used{b.get("width"), std::max(content, b.get("flex_minimum"))};
    root.set_inline_style({.preferred_size=used});
    (void)root.layout_grid({.constraints={used, used}});
    return paint(root);
  } else if (!r.to.empty()) throw std::runtime_error("unexpected lane track mutation");
  if (!b.get("inline_baseline")) return lane_position_bounds(root);
  float baseline;
  if (b.get("top_line")) {
    // The multicol reference exports its earliest line. All text-top
    // references export the same top edge; use their common strut to
    // express that alignment in the baseline coordinates of the test.
    baseline = std::numeric_limits<float>::infinity();
    for (const auto& child : root.children()) {
      const auto& text = dynamic_cast<const AhemBox&>(*child);
      const auto [point, size] = text.layout_bounds().value();
      const auto y = text.grid_baseline(size, {}, false, false).value();
      baseline = std::min(baseline, point.y + y);
    }
  } else baseline = root.block_baseline().value();
  std::ostringstream out;
  out << std::setprecision(9) << baseline << ' ' << lane_position_bounds(root);
  return out.str();
}

} // namespace grid_wpt
