#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/element_text_nodes.hpp"

#include <cmath>
#include <stdexcept>

namespace flex_content_cases {

inline void nested_text() {
  using namespace cgpui;
  FlexElement root(FlexStyle{});
  auto inner = std::make_unique<FlexElement>(FlexStyle{});
  inner->append_text("D");
  auto& atom = *inner;
  root.append_child(std::move(inner));
  const auto& run = dynamic_cast<const LabelElement&>(*atom.children()[0]);
  for (float em : {8.f, 28.f, 28.f}) {
    const auto style = Style{}.with_font({.family="monospace"}).with_font_size(em);
    root.set_box_style(style);
    const auto size = root.layout({}).size;
    const auto expected = LabelElement("D", style).layout({}).size;
    if (run.font_size() != em || std::abs(size.width-expected.width) > .01f ||
        std::abs(atom.layout_bounds()->size.width-expected.width) > .01f ||
        std::abs(run.layout_bounds()->size.width-expected.width) > .01f)
      throw std::runtime_error("nested intrinsic size used stale inherited text metrics");
  }
}

} // namespace flex_content_cases
