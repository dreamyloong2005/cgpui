#pragma once

#include "grid_wpt_style.hpp"
#include "cgpui/ui/grid_text.hpp"

namespace grid_wpt {

// Normal white-space, horizontal Latin, with regular and bold runs sharing
// a baseline. Only an intervening collapsed space permits a break: explicit
// inline spans and the first-letter boundary do not introduce breaks.
class ParagraphBox final : public cgpui::StyledElement, public cgpui::GridIntrinsicMeasurement {
 public:
  ParagraphBox(const Request& r, const cgpui::GridTextColors& colors,
               cgpui::FontDescriptor base = {}, float em = 16, bool centered = false)
      : StyledElement(style_for(r.boxes.front())), colors_(colors), centered_(centered) {
    using namespace cgpui;
    const auto& b = r.boxes.front();
    const auto ink = box_color(b, "ink_");
    strut_ = measure_text(" ", base, em).line_metrics;
    for (std::size_t i = 1; i < r.boxes.size(); ++i) {
      const auto& run = r.boxes[i];
      PaintLabel label(run);
      label.font = base;
      if (run.get("bold")) label.font.weight = font_weight_bold;
      const auto m = label.measure(label.text);
      const bool own = run.values.contains("inline_r");
      const auto color = own ? box_color(run, "inline_") : ink;
      if (label.em != em || m.logical_size.width <= 0 || m.logical_size.height <= 0 ||
          (i == 1 && (label.text.size() != 1 || run.get("space"))))
        throw std::runtime_error("invalid paragraph fragment");
      if (i == 1 || run.get("space")) {
        auto font = base;
        if (run.get("space_bold")) font.weight = font_weight_bold;
        const float gap = i == 1 ? 0 : measure_text(" ", font, em).logical_size.width;
        words_.push_back({runs_.size(), gap});
        maximum_ += gap;
      }
      words_.back().width += m.logical_size.width;
      minimum_ = std::max(minimum_, words_.back().width);
      maximum_ += m.logical_size.width;
      runs_.push_back({std::move(label), m.logical_size, m.line_metrics.baseline, color, own});
    }
  }

  float grid_min_content_width(cgpui::DpiScale) const override { return minimum_; }

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    using namespace cgpui;
    const auto& m = style().margin;
    const auto size = constrain_size({maximum_, 0}, input.constraints);
    const auto& strut = strut_;
    float y = m.top;
    for (std::size_t i = 0; i < words_.size();) {
      const auto begin = i++;
      float width = words_[begin].width;
      while (i < words_.size() && width + words_[i].gap + words_[i].width <= size.width) {
        width += words_[i].gap + words_[i].width;
        ++i;
      }
      float baseline = strut.baseline, descent = strut.line_height - strut.baseline;
      for (auto k = words_[begin].start; k < start(i); ++k) {
        baseline = std::max(baseline, runs_[k].baseline);
        descent = std::max(descent, runs_[k].size.height - runs_[k].baseline);
      }
      float x = centered_ ? (size.width - width) / 2 : 0;
      for (auto j = begin; j < i; ++j) {
        if (j != begin) x += words_[j].gap;
        for (auto k = words_[j].start; k < start(j+1); ++k) {
          auto& run = runs_[k];
          run.point = {x, y + baseline - run.baseline};
          run.color = begin || run.own ? run.ink : k ? colors_.first_line : colors_.first_letter;
          x += run.size.width;
        }
      }
      y += baseline + descent;
    }
    const auto outer = constrain_size({size.width, y + m.bottom}, input.constraints);
    set_layout_bounds({{}, outer});
    return {.size = outer};
  }

  void paint(cgpui::PaintList& list) const override {
    const auto origin = layout_bounds().value().origin;
    for (const auto& run : runs_) {
      const cgpui::Point point{origin.x + run.point.x, origin.y + run.point.y};
      list.fill_text({point, run.size}, run.color, run.label.text, run.label.font, run.label.em);
    }
  }

 private:
  struct Word { std::size_t start; float gap, width = 0; };
  struct Run {
    PaintLabel label;
    cgpui::Size size;
    float baseline;
    cgpui::Color ink;
    bool own;
    cgpui::Point point{};
    cgpui::Color color{};
  };

  std::size_t start(std::size_t word) const {
    return word == words_.size() ? runs_.size() : words_[word].start;
  }
  cgpui::GridTextColors colors_;
  cgpui::TextLineMetrics strut_;
  bool centered_ = false;
  std::vector<Word> words_;
  mutable std::vector<Run> runs_;
  float minimum_ = 0, maximum_ = 0;
};

} // namespace grid_wpt
