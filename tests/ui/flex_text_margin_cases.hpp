#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/element_text_nodes.hpp"

#include <cmath>
#include <stdexcept>

namespace flex_content_cases {

inline void text_margins() {
  using namespace cgpui;
  const auto close = [](float a, float b) { return std::abs(a-b) < .01f; };
  const auto natural = LabelElement("centered").layout({}).size;
  Style style;
  style.margin.left = style.margin.right = 8;
  style.margin.top = style.margin.bottom = 5;
  style.padding.left = style.padding.right = 3;
  style.padding.top = style.padding.bottom = 2;
  const auto check = [&](auto label) {
    FlexElement row(FlexStyle{});
    const auto& run = *label;
    row.append_child(std::move(label));
    const auto size = row.layout({}).size;
    if (!close(size.height, natural.height + 14) || !close(size.width, natural.width + 22))
      throw std::runtime_error("flex text remeasured inside margins twice");
    const auto box = *run.layout_bounds(), ink = *run.text_bounds();
    if (box.origin.x != 8 || box.origin.y != 5 || ink.origin.x != 11 || ink.origin.y != 7 ||
        !close(ink.size.width, natural.width) || !close(ink.size.height, natural.height))
      throw std::runtime_error("flex text inset into its margin twice");
    auto detached = row.remove_child(0);
    (void)detached->layout({});
    const auto standalone = *run.text_bounds();
    if (standalone.origin.x != 11 || standalone.origin.y != 7 || !close(standalone.size.width, natural.width))
      throw std::runtime_error("flex placement leaked into standalone text layout");
  };
  check(std::make_unique<LabelElement>("centered", style));
  TextModel model("centered");
  check(std::make_unique<TextElement>(&model, style));
}

} // namespace flex_content_cases
