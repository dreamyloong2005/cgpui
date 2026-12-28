#pragma once

#include "cgpui/ui/element_style_nodes.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"
#include <stdexcept>

namespace flex_wpt {

// A zero-em inline formatting context has no font ascent or descent.
// The line-height is split equally above and below a zero-size atom.
class EmptyLine final : public cgpui::StyledElement, public cgpui::GridIntrinsicMeasurement {
  float height_;
  bool vertical() const {
    return grid_placement().writing_mode.value_or(cgpui::GridWritingMode::horizontal_tb)
           != cgpui::GridWritingMode::horizontal_tb;
  }

 public:
  EmptyLine(cgpui::Style s, float height, cgpui::AnyElement atom)
      : StyledElement(std::move(s), std::move(atom)), height_(height) {
    if (!(height > 0) || children().size() != 1 || !children()[0]->flex_item().inline_block)
      throw std::runtime_error("expected one inline-block on an empty line");
  }

  float grid_min_content_width(cgpui::DpiScale) const override { return vertical() ? height_ : 0.f; }
  std::optional<float> grid_min_content_height(cgpui::DpiScale) const override {
    return vertical() ? 0.f : height_;
  }

  std::optional<float> grid_baseline(cgpui::Size size, cgpui::DpiScale, bool, bool x) const override {
    if (vertical() != x) return {};
    const float half = height_ / 2;
    return x && grid_placement().writing_mode == cgpui::GridWritingMode::vertical_rl ? size.width - half : half;
  }

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    using namespace cgpui;
    const auto natural = vertical() ? Size{height_, 0} : Size{0, height_};
    const auto size = constrain_size(natural, input.constraints);
    set_layout_bounds({.size=size});
    input.constraints = {};
    const auto atom = children().front()->layout(input).size;
    if (atom.width || atom.height) throw std::runtime_error("nonempty inline atom");
    const float base = grid_baseline(size, input.scale, false, vertical()).value();
    children().front()->place_layout({vertical() ? Point{base, 0} : Point{0, base}, atom});
    return {.size=size};
  }
};

} // namespace flex_wpt
