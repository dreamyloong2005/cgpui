#pragma once

#include "grid_wpt_style.hpp"

namespace grid_wpt {

// One unbreakable Ahem glyph + NBSP. A block reference may have an
// adjacent empty block; it has height but no inline baseline of its own.
class SubgridBaselineRun final : public cgpui::StyledElement, public cgpui::GridIntrinsicMeasurement {
 public:
  explicit SubgridBaselineRun(const Box& b) : StyledElement(style_for(b)), box_(b),
      em_(b.get("baseline_run_em")), empty_(b.get("empty_height")), indent_(b.get("run_margin")) {
    if (!(em_ > 0 && em_ <= 512 && box_.get("underline_em") > 0 && empty_ >= 0 && indent_ >= 0) ||
        (empty_ > 0) != (b.get("empty_width") > 0) || (indent_ && !empty_))
      throw std::runtime_error("invalid decorated Ahem block run");
  }

  float grid_min_content_width(cgpui::DpiScale) const override {
    const auto& p = style().padding;
    return p.left + std::max(box_.get("empty_width"), indent_ + 2 * em_) + p.right;
  }

  std::optional<float> grid_baseline(cgpui::Size, cgpui::DpiScale, bool, bool width) const override {
    if (width) return {};
    return style().padding.top + before() + .8F * em_;
  }

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    const auto& p = style().padding;
    const cgpui::Size natural{grid_min_content_width(input.scale), p.top + empty_ + em_ + p.bottom};
    const auto size = cgpui::constrain_size(natural, input.constraints);
    set_layout_bounds({.size=size});
    return {.size=size};
  }

  void paint(cgpui::PaintList& list) const override {
    using namespace cgpui;
    StyledElement::paint(list);
    const auto [origin, size] = layout_bounds().value();
    const auto& p = style().padding;
    Point pen{origin.x + p.left, origin.y + p.top};
    if (empty_) {
      Point blank{pen.x, pen.y + (box_.get("empty_after") ? em_ : 0)};
      list.fill_rect({blank, {box_.get("empty_width"), empty_}}, box_color(box_, "empty_"));
      pen.x += indent_;
      pen.y += before();
      const auto width = size.width - p.left - p.right - indent_;
      if (width < 2 * em_) throw std::runtime_error("unexpected constrained Ahem control");
      list.fill_rect({pen, {width, em_}}, box_color(box_, "run_"));
    }
    // The grid establishes the underline for both nonbreaking advances.
    const auto y = std::round(pen.y + .8F * em_ + .1F * box_.get("underline_em"));
    list.fill_rect({{pen.x, y}, {2 * em_, 1}}, box_color(box_, "underline_"));
    if (box_.get("leading_nbsp")) pen.x += em_;
    list.fill_rect({pen, {em_, em_}}, box_color(box_, "glyph_"));
  }

 private:
  Box box_;
  float em_, empty_, indent_;
  float before() const { return box_.get("empty_after") ? 0 : empty_; }
};

} // namespace grid_wpt
