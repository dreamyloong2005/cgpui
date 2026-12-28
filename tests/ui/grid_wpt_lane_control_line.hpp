#pragma once

#include "grid_wpt_style.hpp"

namespace grid_wpt {

// A single baseline-aligned inline-block. The paired fixtures have
// identical native widget text, gradient and decorations; compare both
// the stretched parent and its actual child border box, not a dummy fill.
class LaneControlLine final : public cgpui::StyledElement, public cgpui::GridIntrinsicMeasurement {
 public:
  LaneControlLine(const Box& b, const Box& atom) : StyledElement(style_for(b)) {
    using namespace cgpui;
    fill_x = atom.get("width_percent") == 100;
    fill_y = atom.get("height_percent") == 100;
    FontDescriptor body;
    if (b.get("monospace")) body.family = "monospace";
    const auto line = measure_text(" ", body, b.get("text_em")).line_metrics;
    const float height = b.get("line_height", line.line_height);
    above = line.baseline + (height-line.line_height)/2;
    below = height-above;
    if (atom.get("paint_label")) {
      PaintLabel word(atom);
      word.font.family = "Arial";
      const auto text = word.measure(word.text);
      const float dy = atom.get("padding_top") + atom.get("padding_bottom");
      const float dx = atom.get("padding_left") + atom.get("padding_right");
      preferred.width = atom.get("width", text.logical_size.width) + dx;
      preferred.height = atom.get("height", text.line_metrics.line_height) + dy;
      center = text.line_metrics.baseline - text.line_metrics.line_height/2;
      textual = true;
    } else {
      preferred = {atom.get("width"), atom.get("height")};
    }
    if ((!fill_x && preferred.width <= 0) || (!fill_y && preferred.height <= 0) ||
        (fill_x && fill_y) || atom.get("child_count"))
      throw std::runtime_error("invalid inline control geometry");
    children().push_back(std::make_unique<StyledElement>(style_for(atom)));
  }

  float grid_min_content_width(cgpui::DpiScale) const override {
    return preferred.width + style().padding.left + style().padding.right;
  }

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    using namespace cgpui;
    const auto& p = style().padding;
    const auto baseline = [&](float h) { return textual ? h/2 + center : h; };
    const float at = baseline(preferred.height);
    const float line = std::max(above, at) + std::max(below, preferred.height-at);
    const Size size = constrain_size({grid_min_content_width(input.scale), p.top + line + p.bottom},
                                     input.constraints);
    auto used = preferred;
    if (fill_x) used.width = std::max(0.F, size.width-p.left-p.right);
    if (fill_y) used.height = std::max(0.F, size.height-p.top-p.bottom);
    const float y = p.top + std::max(0.F, above-baseline(used.height));
    child()->place_layout({{p.left, y}, used});
    set_layout_bounds({.size=size});
    return {.size=size};
  }

 private:
  cgpui::Size preferred{};
  float above{}, below{}, center{};
  bool textual{}, fill_x{}, fill_y{};
};

} // namespace grid_wpt
