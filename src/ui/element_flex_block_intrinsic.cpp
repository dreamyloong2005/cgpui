#include "element_flex_block_intrinsic_internal.hpp"
#include "element_flex_normal_flow_internal.hpp"
#include "element_grid_layout_internal.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::flex_detail {

float block_line_size(const StyledElement& block, Axis axis, const Dimension& d, float available,
                      float other, LayoutInput input) {
  const auto item = block.flex_item();
  const float room = std::max(0.f, available - d.inset - d.margin.sum());
  if (std::isfinite(available) && !item.inline_block && !floating(item) && d.keyword == GridItemSizing::automatic)
    return room;
  const auto content = block_content(block, axis, other, input);
  if (d.keyword == GridItemSizing::min_content) return content.minimum;
  if (d.keyword == GridItemSizing::fit_content)
    return std::clamp(room, content.minimum, std::max(content.minimum, content.maximum));
  return content.maximum;
}

// CSS Sizing 4: a definite height transfers through a non-replaced box's
// preferred ratio. Its automatic minimum is min-content, not max-content.
float ratio_width_floor(const Element& child, float height, LayoutInput input) {
  const auto* node = grid_detail::unwrap(&child);
  const auto* style = grid_detail::box_style(node);
  const auto& p = child.grid_placement();
  const auto props = child.flex_item();
  if (!style || style->min_size.width || props.zeros.min_width || p.zeros.min_width || p.limits.min_width ||
      p.scrollable_x.value_or(style->overflow == Overflow::hidden) || props.containment.contains_size(true))
    return 0;
  if (const auto* measured = dynamic_cast<const GridIntrinsicMeasurement*>(node)) {
    const auto& pad = style->padding;
    const auto& margin = style->margin;
    return measured->grid_min_content_width(input.scale) - pad.left - pad.right - margin.left - margin.right;
  }
  if (const auto* block = plain_block(node))
    return block_content(*block, {true}, height, input).minimum;
  if (const auto* flex = dynamic_cast<const FlexElement*>(node); flex && flex->css_style()) {
    const auto main = axes(*flex->css_style()).main;
    if (main.horizontal) {
      input.constraints = {{0, height}, {indefinite, height}};
      return nested_main_content(*flex, input, main).minimum;
    }
  }
  return 0;
}

} // namespace cgpui::flex_detail
