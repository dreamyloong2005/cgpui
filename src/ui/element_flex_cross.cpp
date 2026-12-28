#include "element_flex_cross_internal.hpp"

#include "element_flex_stretch_internal.hpp"

#include <algorithm>

namespace cgpui {

StackBox resolve_flex_cross(
    const FlexElement& flex, LayoutInput input, Size content, std::span<const std::size_t> flow,
    std::span<Size> measured, std::span<Size> allocated) {
  const auto children = flex.children();
  const auto& style = flex.box_style();
  const bool stretch = flex.align_items() == AlignItems::stretch;
  const bool row = flex.direction() == FlexDirection::row;
  const auto main = row ? &Size::width : &Size::height;
  const auto cross = row ? &Size::height : &Size::width;
  // Flexbox §9.4: determine each hypothetical cross size using the
  // flexed main size. An auto line must be allowed to grow *or shrink*
  // as the contents rewrap; it is not fixed by the flex-basis probe.
  content.*cross = 0;
  for (const auto i : flow) {
    auto& size = allocated[i];
    const auto& child = *children[i];
    if (stretch) flex_clamp_main(child, row, size);
    if (size.*main != measured[i].*main) {
      auto probe = input;
      probe.constraints = stretch ? flex_stretch_constraints(child, row, style, input.constraints)
                                  : LayoutConstraints{};
      probe.constraints.min_size.*main = probe.constraints.max_size.*main = size.*main;
      measured[i] = child.layout(probe).size;
      size.*cross = measured[i].*cross;
    }
    content.*cross = std::max(content.*cross, size.*cross);
  }
  const auto box = resolve_stack_box(content, style, input.constraints);
  if (stretch) {
    for (const auto i : flow)
      flex_stretch_size(*children[i], row, allocated[i], box.content.*cross);
  }
  return box;
}

} // namespace cgpui
