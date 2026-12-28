#pragma once

#include "grid_wpt_vector_image.hpp"
#include "cgpui/renderer/text/text_measurement.hpp"

namespace grid_wpt {

// The Grid item contains a single baseline-aligned inline image. Use the
// native percentage descendant layout, then add the line's font strut.
class InlineImageBlock : public cgpui::StyledElement, public cgpui::GridIntrinsicMeasurement {
 public:
  using StyledElement::StyledElement;

  float grid_min_content_width(cgpui::DpiScale) const override {
    return child()->layout_bounds().value().size.width;
  }

  std::optional<float> grid_baseline(cgpui::Size, cgpui::DpiScale, bool, bool width) const override {
    if (width) return {};
    return baseline_;
  }

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    auto box = StyledElement::layout(input);
    const auto strut = cgpui::measure_text(" ", {}, 16, input.scale).line_metrics;
    const auto& image = *child();
    const auto h = image.layout_bounds().value().size.height;
    baseline_ = std::max(strut.baseline, h);
    image.offset_layout({0, baseline_ - h});
    const float line = baseline_ + strut.line_height - strut.baseline;
    box.size.height = std::clamp(line + style().margin.bottom, input.constraints.min_size.height,
                                 input.constraints.max_size.height);
    set_layout_bounds({{}, box.size});
    return box;
  }

 private:
  mutable float baseline_ = 0;
};

inline std::string image_margin(const Request& r, const std::string& css) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() != 3 || !r.to.starts_with("<svg ") || !r.to.ends_with("</svg>"))
    throw std::runtime_error("expected one image-containing block");
  const auto& frame = r.boxes[0];
  const auto& b = r.boxes[1];
  const auto& leaf = r.boxes[2];
  const float width = frame.get("width"), margin = b.get("initial_margin");
  const bool dynamic = r.property == "image-margin";
  if (!(width > 0 && width <= 784) || dynamic != (margin > 0) ||
      leaf.get("height_percent") != 100 || b.get("height_percent") != 100)
    throw std::runtime_error("unexpected image resize context");

  GridElement root(checked(parse_grid_template(css, r.context)), {.base=style_for(frame)});
  const Size ratio{leaf.get("view_width"), leaf.get("view_height")};
  // A ratio-only image in an ordinary block uses its available inline
  // extent as the fallback width while its 100% height is indefinite.
  const Size viewport{width, width * ratio.height / ratio.width};
  auto src = checked(svg_image_source({1}, ratio, r.to).with_intrinsic_size(
      {.ratio=ratio, .default_size=viewport}));
  const auto asset = src.asset();
  auto node = std::make_unique<ImageElement>(ImageElementKind::image, std::move(src),
                                             StyleState{.base=style_for(leaf)});
  auto& image = *node;
  configure(image, leaf, {});
  auto item = std::make_unique<InlineImageBlock>(style_for(b), std::move(node));
  auto& block = *item;
  root.children().push_back(std::move(item));
  const auto flush = [&](float value) {
    GridPlacement placement;
    if (value) placement.margin.bottom = GridEdgeLength{value};
    configure(block, b, placement);
    (void)root.layout_grid({});
    if (block.style().margin.bottom != value || !image.layout_bounds())
      throw std::runtime_error("stale inline image after margin reflow");
  };
  if (dynamic) {
    flush(margin);
    flush(0);
    flush(margin);
  }
  flush(0);
  PaintList list;
  root.paint(list);
  if (list.commands().size() != 1 || image.source().svg_source() != r.to ||
      list.commands().front().kind != PaintCommandKind::image)
    throw std::runtime_error("expected one inline image command");
  const auto size = root.layout_bounds().value().size;
  std::ostringstream out;
  out << std::setprecision(9) << size.width << ' ' << size.height << ' ' << root.block_baseline().value()
      << ' ' << vector_commands(list, asset);
  return out.str();
}

} // namespace grid_wpt
