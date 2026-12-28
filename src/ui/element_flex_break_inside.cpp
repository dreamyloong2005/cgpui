#include "element_flex_break_inside_internal.hpp"

#include "cgpui/ui/element_layout_nodes.hpp"
#include "element_flex_axes_internal.hpp"
#include "element_flex_fragment_extent_internal.hpp"
#include "element_grid_breaks_internal.hpp"

#include <algorithm>

namespace cgpui::flex_detail {

void merge_inside(std::vector<FlexBreakpoint>& points, const BreakBands& groups,
                  const FragmentSlots& slots, std::size_t begin, std::size_t end,
                  float total, FlexBreak inside) {
  const auto previous = points.size();
  const bool shared = end-begin > 1 && groups.sources.size() > groups.bands.size();
  for (auto i = begin; i < end; ++i) {
    // A serial ancestor can consume an entire singleton line's breaks
    // even if another line has several flex items. Never flatten a cut
    // inside just one of multiple parallel items into the shared stream.
    if (shared && (!slots.items[i].first_on_line ||
        (i+1 < end && !slots.items[i+1].first_on_line))) continue;
    const float offset = slots.origin + slots.items[i].border_start;
    for (auto point : groups.interior[i]) {
      point.offset += offset;
      if (point.offset <= 0 || point.offset + point.gutter >= total) continue;
      point.rule = std::max(point.rule, inside);
      points.push_back(point);
    }
  }
  if (previous == points.size()) return;
  std::stable_sort(points.begin(), points.end(), [](const auto& a, const auto& b) {
    return a.offset < b.offset;
  });
  std::size_t count = 0;
  for (auto point : points) {
    if (count && point.offset <= points[count-1].offset + points[count-1].gutter) {
      auto& old = points[count-1];
      old.rule = std::max(old.rule, point.rule);
      old.gutter = std::max(old.gutter, point.offset + point.gutter - old.offset);
    } else points[count++] = point;
  }
  points.resize(count);
}

std::vector<FlexBreakpoint> inside_points(const FlexElement& child, const BreakBands& groups,
                                         const FragmentSlots& slots, Axis parent,
                                         GridFragmentainer host) {
  const auto [main, cross] = axes(*child.css_style());
  const auto block = main.inline_axis ? cross : main;
  const bool horizontal = parent.horizontal;
  const auto& placement = child.grid_placement();
  // Only a serial stream may offer its interior points to a parent. Never
  // impose an orthogonal or parallel sibling's break on the whole subtree.
  if (block.horizontal != horizontal || groups.starts.size() > 1 ||
      (horizontal ? placement.scrollable_x : placement.scrollable_y).value_or(false)) return {};
  const auto bounds = child.layout_bounds();
  if (!bounds) return {};
  const bool reverse = block.reversed != block.flow_reversed;
  const auto total = fragment_extent(child, *bounds, horizontal, reverse).total;
  const auto inside = grid_detail::avoid_inside(placement.breaks, host) ? FlexBreak::avoid : FlexBreak::automatic;
  FlexBreak before{}, after{};
  std::vector<FlexBreakpoint> points;
  project_breaks(groups.bands, slots, total, block.flow_reversed, inside, before, after, points);
  merge_inside(points, groups, slots, 0, groups.sources.size(), total, inside);
  // Nested breaks are in the child's logical block coordinates. Reflect
  // both edges of each discarded gutter about its border box, not the
  // visible overflow. Flex and wrap reversals are already in the slots.
  if (reverse != (parent.reversed != parent.flow_reversed)) {
    const float extent = horizontal ? bounds->size.width : bounds->size.height;
    for (auto& point : points) point.offset = extent - (point.offset + point.gutter);
    std::reverse(points.begin(), points.end());
  }
  return points;
}

} // namespace cgpui::flex_detail
