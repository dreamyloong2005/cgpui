#pragma once

#include "grid_wpt_style.hpp"

namespace grid_wpt {

// F<br><x>x</x> has a visible first line and one hidden block.
// <x>x</x><br>L adds an empty anonymous line before the visible last
// line. All lines use the same monospace face, including the hidden x.
class LaneHiddenLine final : public cgpui::StyledElement, public cgpui::GridIntrinsicMeasurement {
 public:
  explicit LaneHiddenLine(Box b) : StyledElement(style_for(b)), box_(std::move(b)) {
    const PaintLabel label(box_);
    const auto glyph = label.measure(label.text);
    const auto metrics = glyph.line_metrics;
    advance_ = std::max(glyph.logical_size.width, label.measure("x").logical_size.width);
    measure_paint_label(box_);
    step_ = box_.get("line_height");
    ascent_ = metrics.baseline + (step_ - metrics.line_height) / 2;
    vertical_ = box_.get("vertical") != 0;
    rl_ = box_.get("vertical_rl") != 0;
    visible_ = box_.get("hidden_before") ? 2 : 0;
    block_ = (visible_ ? 3 : 2) * step_;
    if (!(advance_ > 0 && step_ > 0) || label.text.size() != 1)
      throw std::runtime_error("invalid monospace line group");
  }

  float grid_min_content_width(cgpui::DpiScale) const override {
    return style().padding.left + (vertical_ ? block_ : advance_) + style().padding.right;
  }
  std::optional<float> grid_min_content_height(cgpui::DpiScale) const override {
    if (vertical_) return advance_ + style().padding.top + style().padding.bottom;
    return {};
  }
  std::optional<float> grid_baseline(cgpui::Size size, cgpui::DpiScale, bool last, bool width) const override {
    if (width != vertical_) return {};
    const auto line = last ? block_ - step_ : 0;
    const auto& p = style().padding;
    if (!vertical_) return p.top + line + ascent_;
    return rl_ ? size.width - p.right - line - step_/2 : p.left + line + step_/2;
  }

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    const auto& p = style().padding;
    const auto h = p.top + (vertical_ ? advance_ : block_) + p.bottom;
    const auto size = cgpui::constrain_size({grid_min_content_width(input.scale), h}, input.constraints);
    words_.wrap(box_, advance_);
    words_.place(box_, size.width - p.left - p.right, size.height - p.top - p.bottom);
    auto& origin = words_.runs.at(0).origin;
    (vertical_ ? origin.x : origin.y) += (rl_ ? -1 : 1) * visible_ * step_;
    set_layout_bounds({.size=size});
    return {.size=size};
  }

  void paint(cgpui::PaintList& list) const override {
    StyledElement::paint(list);
    const auto at = layout_bounds()->origin;
    auto line = words_.runs.at(0);
    line.origin.x += at.x + style().padding.left;
    line.origin.y += at.y + style().padding.top;
    const auto offset = box_.get("through") ? step_/2 : ascent_;
    if (vertical_) {
      line.origin.x += step_ - offset;
      line.size.width = 1;
    } else {
      line.origin.y += offset;
      line.size.height = 1;
    }
    const auto lime = cgpui::rgb(0, 255, 0);
    if (!box_.get("through")) list.fill_rect(line, lime);
    draw_label(list, box_, words_, style(), at);
    if (box_.get("through")) list.fill_rect(line, lime);
  }
 private:
  Box box_;
  float step_, ascent_, advance_, block_;
  int visible_;
  bool vertical_, rl_;
  mutable WordLayout words_;
};

} // namespace grid_wpt
