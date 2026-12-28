#include "element_flex_ratio_internal.hpp"
#include "element_flex_block_internal.hpp"
#include "element_grid_layout_internal.hpp"

#include <algorithm>

namespace cgpui::flex_detail {

float ratio_cross(const Item& item, const Context& ctx) {
  const auto cross = ctx.axes.cross;
  const auto room = item.main_size - item.main.inset;
  const auto size = item.ratio_border_box ? item.main_size / item.ratio - item.cross.inset
                                           : room / item.ratio;
  // CSS Sizing §4.3: an auto, ratio-dependent non-replaced block must
  // also fit its contents. Resolve them at the final flexed main size.
  const auto* block = plain_block(grid_detail::unwrap(item.node));
  if (!block || !item.auto_cross || item.props.containment.contains_size(cross.inline_axis) ||
      !auto_minimum(*item.node, block->style(), item.props, cross.horizontal)) return size;
  return std::max(size, block_content(*block, cross, room, ctx.input).minimum);
}

} // namespace cgpui::flex_detail
