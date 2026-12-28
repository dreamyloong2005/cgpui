#pragma once

#include "grid_wpt_style.hpp"
#include "cgpui/ui/scroll.hpp"

namespace grid_wpt {

// A block with hard and soft breaks. Its initial scroll position is the
// baseline coordinate space; only paint moves with the scroll offset.
class BaselineScroller final : public cgpui::StyledElement, public cgpui::GridIntrinsicMeasurement {
 public:
  explicit BaselineScroller(Box box) : StyledElement(style_for(box)), b_(std::move(box)) {
    const PaintLabel label(b_);
    measure_paint_label(b_);
    const auto metrics = label.measure(label.text).line_metrics;
    ascent_ = metrics.baseline + (b_.get("line_height") - metrics.line_height) / 2;
    float advance = 0;
    std::vector<float> widths;
    for (int i = 0; b_.values.contains("word_"+std::to_string(i)); ++i) {
      if (i == b_.get("break_one") || i == b_.get("break_two")) {
        widths.push_back(-2);
        advance = 0;
      }
      widths.push_back(b_.get("word_"+std::to_string(i)));
      advance += (advance ? b_.get("space_width") : 0) + widths.back();
      preferred_ = std::max(preferred_, advance);
    }
    if (std::count(widths.begin(), widths.end(), -2.F) != 2 || !(b_.get("bar_width") > 0))
      throw std::runtime_error("expected three scrolling lines");
    for (std::size_t i = 0; i < widths.size(); ++i) b_.values["word_"+std::to_string(i)] = widths[i];
  }

  float grid_min_content_width(cgpui::DpiScale) const override {
    return b_.get("bar_width")+b_.get("min_content");
  }

  std::optional<float> grid_baseline(cgpui::Size, cgpui::DpiScale, bool last, bool width) const override {
    if (width) return {};
    return style().padding.top + ascent_ + (last ? (words_.lines-1)*b_.get("line_height") : 0);
  }

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    using namespace cgpui;
    const float bar = b_.get("bar_width");
    const auto top = style().padding.top;
    const auto size = constrain_size({preferred_ + bar, top + b_.get("height")}, input.constraints);
    const auto client = std::max(0.F, size.width-bar);
    words_.wrap(b_, client);
    scroll_.set_viewport_size({client, size.height});
    scroll_.set_content_size({client, top + words_.lines*b_.get("line_height")});
    set_layout_bounds({.size=size});
    return {.size=size};
  }

  void scroll_top(float value) {
    scroll_.set_offset({0, value});
    if (!(scroll_.offset().y > 0)) throw std::runtime_error("missing initial scroll overflow");
  }

  void paint(cgpui::PaintList& list) const override {
    const auto pos = layout_bounds()->origin;
    const auto size = scroll_.viewport_size();
    if (!(scroll_.offset().y > 0 && size.width > 0))
      throw std::runtime_error("lost scrolling item offset on resize");
    list.push_clip({pos, size});
    draw_label(list, b_, words_, style(), {pos.x, pos.y-scroll_.offset().y});
    list.pop_clip();
    // Deterministic classic track and thumb, sized from the used scroll range.
    const auto x = pos.x+size.width, w = b_.get("bar_width");
    const auto ratio = size.height/scroll_.content_size().height;
    list.fill_rect({{x, pos.y}, {w, size.height}}, cgpui::rgb(240, 240, 240));
    list.fill_rect({{x, pos.y+scroll_.offset().y*ratio}, {w, size.height*ratio}}, cgpui::rgb(160, 160, 160));
  }
 private:
  Box b_;
  float preferred_ = 0, ascent_ = 0;
  mutable WordLayout words_;
  mutable cgpui::ScrollState scroll_;
};

} // namespace grid_wpt
