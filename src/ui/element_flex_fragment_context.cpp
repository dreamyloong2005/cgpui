#include "element_flex_fragment_context_internal.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"

#include <algorithm>

namespace cgpui::flex_detail {

FragmentSlots FragmentContext::opposed(const FragmentSlots& layout, BreakBands& groups, float border_size) {
  auto reflected = layout;
  reflected.origin = border_size - layout.origin - layout.extent;
  for (std::size_t i = 0; i < reflected.items.size(); ++i) {
    auto& item = reflected.items[i];
    const auto& source = layout.items[i];
    item.border_start = layout.extent - source.border_end;
    item.border_end = layout.extent - source.border_start;
    std::swap(item.start_margin, item.end_margin);
    // The bands themselves are measured from flex-start and projected
    // later. Child cuts, however, are already relative to block-start.
    auto& cuts = groups.interior[i];
    const auto size = source.border_end - source.border_start;
    for (auto& cut : cuts) cut.offset = size - (cut.offset + cut.gutter);
    std::reverse(cuts.begin(), cuts.end());
  }
  return reflected;
}

} // namespace cgpui::flex_detail

namespace cgpui {

Result<FlexFragmentFlow> flex_fragment_flow(
    const FlexElement& root, float extent, float first, GridFragmentainer host) {
  if (!root.css_style() || !root.layout_bounds())
    return std::unexpected(Error{ErrorCode::invalid_argument, "CSS Flex layout required before pagination"});
  const auto [main, cross] = flex_detail::axes(*root.css_style());
  const auto block = main.inline_axis ? cross : main;
  return flex_detail::flex_fragment_flow(root, extent, first, host, block.reversed != block.flow_reversed);
}

} // namespace cgpui
