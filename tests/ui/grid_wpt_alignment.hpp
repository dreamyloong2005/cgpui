#pragma once

#include "grid_wpt_baseline.hpp"
#include "grid_wpt_alignment_controls.hpp"
#include "grid_wpt_alignment_container.hpp"
#include "grid_wpt_alignment_inline.hpp"
#include "grid_wpt_alignment_synthesis.hpp"
#include "grid_wpt_inline_line.hpp"
#include "grid_wpt_items.hpp"
#include "grid_wpt_lane_line.hpp"
#include "grid_wpt_paint.hpp"

namespace grid_wpt {

// Fully occupied lines of percentage-width inline canvases. No anonymous
// spacing survives their line breaks, and the line-height strut is zero.
class CanvasLines final : public cgpui::StyledElement, public cgpui::GridIntrinsicMeasurement {
 public:
  using StyledElement::StyledElement;

  float grid_min_content_width(cgpui::DpiScale) const override { return 0; }

  std::optional<float> grid_baseline(cgpui::Size size, cgpui::DpiScale, bool last, bool width) const override {
    if (width) return {};
    return last ? size.height : first_;
  }

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    using namespace cgpui;
    const auto width = input.constraints.max_size.width;
    float height = 0, used = 0;
    for (const auto& image : children()) {
      LayoutInput line = input;
      line.constraints = {};
      line.constraints.max_size.width = width;
      const auto size = image->layout(line).size;
      image->place_layout({{0, height}, size});
      if (!height) first_ = size.height;
      height += size.height;
      used = std::max(used, size.width);
    }
    const auto size = constrain_size({used, height}, input.constraints);
    set_layout_bounds({.size=size});
    return {.size=size};
  }

 private:
  mutable float first_ = 0;
};

inline std::string alignment_layout(const Request& r, const std::string& source) {
  using namespace cgpui;
  if (r.property == "alignment-control") return alignment_control(r, source);
  if (r.property == "alignment-container") return alignment_container(r);
  if (r.property == "alignment-line") return alignment_line(r, source);
  if (r.property == "alignment-synthesis") return synthesis_group(r, source);
  if (r.kind != "reftest" || r.boxes.size() < 2)
    throw std::runtime_error("expected a baseline diagram");
  const auto& frame = r.boxes.front();
  auto style = style_for(frame);
  if (r.property == "alignment-ratio") {
    const auto ratio = checked(parse_grid_placement(r.underlying, r.context)).aspect_ratio.value();
    // CSS Sizing 4 §4.3: transfer the constrained width, but keep the
    // automatic minimum of the non-scrollable block. With one definite
    // child, min-content and its unforced natural block size coincide.
    const float width = std::clamp(style.preferred_size.width, style.min_size.width, style.max_size.width);
    style.min_size.height = width * ratio.height / ratio.width;
  }
  GridElement root(checked(parse_grid_template(source, r.context)), {.base=style});
  Images images;
  for (std::size_t i = 1; i < r.boxes.size();) {
    const auto& b = r.boxes[i];
    AnyElement item;
    if (b.get("canvas_lines")) {
      ++i;
      if (b.get("child_count") < 2) throw std::runtime_error("missing inline canvases");
      auto block = std::make_unique<CanvasLines>(style_for(b));
      for (int j = 0; j < b.get("child_count"); ++j) {
        const auto& image = r.boxes.at(i);
        if (!image.get("image_canvas") || image.get("width_percent") != 100)
          throw std::runtime_error("expected full width inline canvas");
        block->children().push_back(build_item(r, i, images));
      }
      item = std::move(block);
    } else if (b.get("break_after")) {
      ++i;
      item = std::make_unique<LaneLine>(b);
    } else if (b.get("empty_break")) {
      ++i;
      auto box = b;
      const auto line = measure_text(" ").line_metrics;
      box.values["line_height"] = line.line_height;
      box.values["baseline_y"] = line.baseline;
      item = std::make_unique<AhemBox>(std::move(box), style_for(b));
    } else {
      root.children().push_back(build_item(r, i, images));
      continue;
    }
    configure(*item, b, checked(parse_grid_placement(b.css, r.context)));
    root.children().push_back(std::move(item));
  }
  if (r.property == "alignment-flex-pair")
    layout_baseline_pair(root, frame.get("text_control") != 0);
  else if (r.property == "alignment-grid" || r.property == "alignment-ratio") {
    (void)root.layout_grid({});
    if (frame.get("body_strut")) align_inline_grid(root);
  } else throw std::runtime_error("unexpected alignment host");
  return paint(root, images, &frame);
}

} // namespace grid_wpt
