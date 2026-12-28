#include "element_flex_alignment_internal.hpp"

#include <algorithm>

namespace cgpui::flex_detail {

Distribution content_distribution(const FlexElement& root, FlexAlign align, float remaining,
                                  std::size_t count, Axis axis, bool safe) {
  // CSSWG #11937: safe overflow in a scroll container must fall back
  // toward the scroll origin. When reversed, logical start would put
  // content on the unreachable side of the scrollport. An explicit
  // non-scrolling axis (overflow:clip) overrides the box's paint clip.
  if (safe && remaining < 0 && axis.flow_reversed) {
    const auto& p = root.grid_placement();
    const auto scroll = axis.horizontal ? p.scrollable_x : p.scrollable_y;
    if (scroll.value_or(root.box_style().overflow == Overflow::hidden)) return {};
  }
  return distribute(align, remaining, count, axis, safe);
}

float cross_position(Item& item, const Line& line, Axis axis) {
  const auto& c = item.cross;
  const auto& m = c.margin;
  const float room = line.cross - m.sum();
  const float extra = room - item.cross_size;
  if (m.auto_before || m.auto_after) {
    if (extra > 0) return m.before + (m.auto_before ? (m.auto_after ? extra / 2 : extra) : 0);
    return m.before + (axis.flow_reversed ? extra : 0);
  }
  if (item.align == FlexAlign::stretch && item.auto_cross)
    item.cross_size = std::clamp(room - c.inset, c.low, c.high) + c.inset;
  if (item.align == FlexAlign::baseline || item.align == FlexAlign::last_baseline)
    return (item.last_group ? line.cross - line.last : line.first) - item.baseline;
  return m.before + offset(item.align, room - item.cross_size, axis, item.safe, item.self_reversed);
}

} // namespace cgpui::flex_detail
