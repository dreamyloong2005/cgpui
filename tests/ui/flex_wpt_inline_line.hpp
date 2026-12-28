#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/element_style_nodes.hpp"
#include "flex_wpt_inline_text.hpp"

#include <algorithm>
#include <stdexcept>
#include <vector>

namespace flex_wpt {

// One line of adjacent atomic inlines. The atomic boxes themselves remain
// native elements. An empty (or clipped) inline-block exports its lower edge.
class InlineLine final : public cgpui::StyledElement {
 public:
  InlineLine(cgpui::Style style, float ahem) : StyledElement(std::move(style)), em_(ahem) {}

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    using namespace cgpui;
    if (const auto mixed = text_line(*this, input)) return *mixed;
    float ascent = em_ * .8F, descent = em_ * .2F, width = 0;
    std::vector<float> baselines;
    for (const auto& child : children()) {
      auto constraints = input;
      if (const auto* block = dynamic_cast<const StyledElement*>(child.get())) {
        // A definite inline-block remains fixed even when its contents overflow.
        const auto preferred = block->style().preferred_size;
        if (preferred.width > 0)
          constraints.constraints.min_size.width = constraints.constraints.max_size.width = preferred.width;
        if (preferred.height > 0)
          constraints.constraints.min_size.height = constraints.constraints.max_size.height = preferred.height;
      }
      const auto size = child->layout(constraints).size;
      const auto* flex = dynamic_cast<const FlexElement*>(child.get());
      if (flex && !flex->css_style()->inline_flex) throw std::runtime_error("not inline flex");
      if (!flex && !child->flex_item().inline_block) throw std::runtime_error("not atomic");
      const auto m = flex ? flex->box_style().margin : EdgeSizes{};
      const float baseline = flex ? flex->block_baseline(false).value_or(size.height + m.bottom) : size.height;
      baselines.push_back(baseline);
      width += size.width + m.left + m.right;
      ascent = std::max(ascent, baseline + m.top);
      descent = std::max(descent, size.height - baseline + m.bottom);
    }
    if (width > input.constraints.max_size.width) throw std::runtime_error("inline wrapping required");
    float x = 0;
    for (std::size_t i = 0; i < children().size(); ++i) {
      const auto& child = children()[i];
      const auto size = child->layout_bounds().value().size;
      const auto* flex = dynamic_cast<const FlexElement*>(child.get());
      const auto m = flex ? flex->box_style().margin : EdgeSizes{};
      child->place_layout({{x + m.left, ascent - baselines[i]}, size});
      x += size.width + m.left + m.right;
    }
    const Size line{input.constraints.max_size.width, ascent + descent};
    set_layout_bounds({{}, line});
    return {.size=line};
  }

 private:
  float em_;
};

} // namespace flex_wpt
