#include "element_grid_layout_internal.hpp"
#include "element_grid_position_internal.hpp"

#include <algorithm>

namespace cgpui {

Point grid_relative_offset(const Element& element, Size basis, bool reverse_x, bool reverse_y) {
  const auto [inset, set] = grid_detail::positioned_insets(element, basis);
  return {set.right && (!set.left || reverse_x) ? -inset.right : inset.left,
          set.bottom && (!set.top || reverse_y) ? -inset.bottom : inset.top};
}

namespace grid_detail {
namespace {

// CSS Position §3.4 constrains the border edge against the sticky view
// rectangle, but uses the position box to limit travel inside the host.
float sticky_axis(Edges margin_box, Edges margin, Edges host, Edges view,
                  bool low, bool high, bool reverse) {
  if (!low && !high) return margin_box.start;
  const float start = margin_box.start + margin.start;
  const float end = margin_box.end - margin.end;
  // Reduce logical end inset (possibly below zero) for an oversized box.
  if (view.end - view.start < end - start) {
    if (reverse) view.start = view.end - (end - start);
    else view.end = view.start + (end - start);
  }
  const float before = std::min(margin.start, positive(margin_box.start - host.start));
  const float after = std::min(margin.end, positive(host.end - margin_box.end));
  if (low && start < view.start)
    return margin_box.start + std::min(view.start - start, positive(host.end - end - after));
  if (high && end > view.end)
    return margin_box.start - std::min(end - view.end, positive(start - before - host.start));
  return margin_box.start;
}

} // namespace

Point sticky_origin(const Element& element, const GridStickyPosition& sticky, Rect box,
                    Rect content, bool reverse_x, bool reverse_y) {
  const auto& port = sticky.scrollport;
  const auto [inset, set] = positioned_insets(element, port.size);
  const auto cb = sticky.containing_block.value_or(content);
  const auto* style = box_style(unwrap(&element));
  const auto m = style ? style->margin : EdgeSizes{};
  return {
      sticky_axis({box.origin.x, box.origin.x + box.size.width}, {m.left, m.right},
                  {cb.origin.x, cb.origin.x + cb.size.width},
                  {port.origin.x + inset.left, port.origin.x + port.size.width - inset.right},
                  set.left, set.right, reverse_x),
      sticky_axis({box.origin.y, box.origin.y + box.size.height}, {m.top, m.bottom},
                  {cb.origin.y, cb.origin.y + cb.size.height},
                  {port.origin.y + inset.top, port.origin.y + port.size.height - inset.bottom},
                  set.top, set.bottom, reverse_y),
  };
}

} // namespace grid_detail
} // namespace cgpui
