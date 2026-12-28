#pragma once

#include "grid_wpt_style.hpp"

namespace grid_wpt {

// Each hard line consists of one Latin glyph. Ahem has a square advance
// and an 80% ascent. System glyphs use CGPUI font metrics and atlas paint.
class BaselineSpan final : public cgpui::StyledElement, public cgpui::GridIntrinsicMeasurement {
 public:
  explicit BaselineSpan(const Box& b) : StyledElement(style_for(b)), b_(b) {
    lines_ = static_cast<int>(b_.get("hard_lines"));
    em_ = b_.get("text_em");
    if (lines_ < 1 || lines_ > 2 || !(em_ > 0 && em_ <= 128))
      throw std::runtime_error("expected single-glyph lines");
    if (b_.get("paint_label")) {
      const PaintLabel label(b_);
      if (label.text != (lines_ == 1 ? "A" : "A A"))
        throw std::runtime_error("unsupported native baseline letters");
      const auto run = label.measure("A");
      advance_ = run.logical_size.width;
      height_ = run.logical_size.height;
      ascent_ = run.line_metrics.baseline;
    } else {
      advance_ = height_ = em_;
      ascent_ = em_ * 0.8F;
    }
  }

  float grid_min_content_width(cgpui::DpiScale) const override { return natural().width; }

  std::optional<float> grid_min_content_height(cgpui::DpiScale) const override {
    if (b_.get("vertical")) return natural().height;
    return {};
  }

  std::optional<float> grid_baseline(cgpui::Size size, cgpui::DpiScale, bool last, bool width) const override {
    const auto& s = style();
    if (width != bool(b_.get("vertical"))) return {};
    const float offset = last ? (lines_-1)*height_ : 0;
    if (!width) return s.margin.top + s.padding.top + offset + ascent_;
    if (b_.get("vertical_rl")) return size.width - s.margin.right - s.padding.right - offset - ascent_;
    return s.margin.left + s.padding.left + offset + height_ - ascent_;
  }

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    const auto size = cgpui::constrain_size(natural(), input.constraints);
    set_layout_bounds({.size=size});
    return {.size=size};
  }

  void paint(cgpui::PaintList& list) const override {
    using namespace cgpui;
    if (b_.get("visibility_hidden")) return;
    StyledElement::paint(list);
    const auto& s = style();
    const auto [origin, size] = layout_bounds().value();
    const auto [dx, dy] = edges();
    const Point p{origin.x + s.margin.left + s.padding.left, origin.y + s.margin.top + s.padding.top};
    if (b_.values.contains("content_fill_r"))
      list.fill_rect({p, {size.width-dx, size.height-dy}}, box_color(b_, "content_fill_"));
    WordLayout words;
    for (int i = 0; i < lines_; ++i) {
      Rect run{{0, i*height_}, {advance_, height_}};
      if (b_.get("vertical")) run = {{i*height_, 0}, {height_, advance_}};
      words.runs.push_back(run);
    }
    words.place(b_, size.width-dx, size.height-dy);
    if (b_.get("paint_label")) return draw_label(list, b_, words, s, origin);
    for (auto run : words.runs) {
      run.origin.x += p.x;
      run.origin.y += p.y;
      list.fill_rect(run, box_color(b_, "ink_"));
    }
  }

 private:
  Box b_;
  int lines_;
  float em_, advance_, height_, ascent_;
  cgpui::Size edges() const {
    const auto& s = style();
    return {s.margin.left + s.margin.right + s.padding.left + s.padding.right,
            s.margin.top + s.margin.bottom + s.padding.top + s.padding.bottom};
  }
  cgpui::Size natural() const {
    auto [w, h] = edges();
    const bool vertical = b_.get("vertical");
    return {w + b_.get("width", vertical ? height_*lines_ : advance_),
            h + b_.get("height", vertical ? advance_ : height_*lines_)};
  }
};
} // namespace grid_wpt
