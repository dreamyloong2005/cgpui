#pragma once

#include "grid_wpt_lanes_measurement.hpp"
#include "grid_wpt_style.hpp"

namespace grid_wpt {

// A block of normal-flow words, optionally the anonymous flex item of
// a one-line flex container. Measurement, exported baselines and paint
// share the same native wrap decisions, including hard breaks.
class LaneLine final : public cgpui::StyledElement, public cgpui::GridIntrinsicMeasurement {
 public:
  explicit LaneLine(const Box& box) : StyledElement(style_for(box)), b(box) {
    if (b.get("paint_label")) {
      measure_paint_label(b);
      const PaintLabel label(b);
      const auto measured = label.measure(label.text);
      const auto line = measured.line_metrics;
      ascent = line.baseline + (b.get("line_height") - line.line_height) / 2;
      underline = measured.shape_run.font_metrics.underline_position;
      weight = std::max(1.F, std::round(measured.shape_run.font_metrics.underline_thickness));
      if (b.get("break_after")) {
        const int start = static_cast<int>(b.get("break_after"));
        int i = start;
        while (b.values.contains("word_" + std::to_string(i))) ++i;
        if (i == start) throw std::runtime_error("missing words after break");
        auto split = label.text.find(' ');
        for (int k = 1; k < start && split != std::string::npos; ++k) split = label.text.find(' ', split+1);
        if (split == std::string::npos) throw std::runtime_error("invalid hard break");
        b.values["max_content"] = std::max(label.measure(label.text.substr(0, split)).logical_size.width + b.get("first_indent"),
                                           label.measure(label.text.substr(split+1)).logical_size.width);
        for (; i > start; --i)
          b.values["word_" + std::to_string(i)] = b.get("word_" + std::to_string(i-1));
        b.values["word_" + std::to_string(i)] = -2;
      }
    } else if (b.values.contains("glyph_r")) {
      ascent = b.get("line_height") * .8F;
      underline = b.get("line_height") * .1F;
    }
    height = b.get("line_height");
    vertical = b.get("vertical") != 0;
  }

  float grid_min_content_width(cgpui::DpiScale) const override {
    return b.get("width", vertical ? height : b.get("min_content")) + lane_dx(b);
  }
  std::optional<float> grid_min_content_height(cgpui::DpiScale) const override {
    if (!vertical) return {};
    return b.get("height", b.get("min_content")) + lane_dy(b);
  }

  float synthesized(cgpui::Size size, bool width, bool central) const {
    const auto& m = style().margin;
    if (central)
      return width ? (size.width + m.left - m.right)/2 : (size.height + m.top - m.bottom)/2;
    return width ? m.left : size.height-m.bottom;
  }

  std::optional<float> grid_baseline(cgpui::Size size, cgpui::DpiScale,
                                     bool last, bool width) const override {
    if (width != vertical || !is_label(b)) return {};
    const auto& s = style();
    const float line = (last ? (words.lines - 1)*height : 0) + shift;
    if (!vertical) return s.margin.top + s.padding.top + line + ascent;
    const float at = b.get("sideways") ? ascent : height/2;
    return b.get("vertical_rl") ? size.width - s.margin.right - s.padding.right - line - at :
                                  s.margin.left + s.padding.left + line + height - at;
  }

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    using namespace cgpui;
    auto limits = input.constraints;
    const auto dx = lane_dx(b), dy = lane_dy(b);
    const auto& s = style();
    limits.min_size.width = std::max(limits.min_size.width, s.min_size.width);
    limits.min_size.height = std::max(limits.min_size.height, s.min_size.height);
    const float available = vertical ? limits.max_size.height-dy : limits.max_size.width-dx;
    words.wrap(b, std::min(available, b.get(vertical ? "height" : "width", available)));
    const float length = b.get("max_content");
    const float block = is_label(b) ? words.lines*height : 0;
    const Size natural{b.get("width", vertical ? block : length) + dx,
                       b.get("height", vertical ? length : block) + dy};
    const auto size = constrain_size(natural, limits);
    words.place(b, size.width-dx, size.height-dy);
    const auto extra = (vertical ? size.width-dx : size.height-dy) - block;
    shift = b.get("line_end") ? extra : b.get("line_center") ? extra / 2 : 0;
    for (auto& run : words.runs) {
      if (vertical) run.origin.x += b.get("vertical_rl") ? -shift : shift;
      else run.origin.y += shift;
      if (b.get("inline_center")) {
        if (vertical) run.origin.y = (size.height - dy - run.size.height) / 2;
        else run.origin.x = (size.width - dx - run.size.width) / 2;
      }
    }
    set_layout_bounds({.size=size});
    return {.size=size};
  }

  void paint(cgpui::PaintList& list) const override {
    using namespace cgpui;
    StyledElement::paint(list);
    const auto& s = style();
    const auto origin = layout_bounds()->origin;
    const auto ink = box_color(b, "ink_");
    const Point p{origin.x+s.margin.left+s.padding.left, origin.y+s.margin.top+s.padding.top};
    for (auto run : words.runs) {
      run.origin.x += p.x;
      run.origin.y += p.y;
      if (b.get("underline")) {
        auto line = run;
        if (vertical) {
          line.origin.x = std::round(line.origin.x + height - ascent - underline);
          line.size.width = weight;
        } else {
          line.origin.y = std::round(line.origin.y + ascent + underline);
          line.size.height = weight;
        }
        list.fill_rect(line, ink);
      }
      if (!b.values.contains("glyph_r")) continue;
      if (b.get("accent_words")) {
        if (vertical) {
          run.origin.x += .2F*height;
          run.size.width = .8F*height;
        } else run.size.height = .8F*height;
      }
      list.fill_rect(run, ink);
    }
    if (b.get("paint_label")) draw_label(list, b, words, s, origin);
  }

  Box b;
 private:
  bool vertical;
  float height, ascent = 0, underline = 0, weight = 1;
  mutable WordLayout words;
  mutable float shift = 0;
};

} // namespace grid_wpt
