#include "cgpui/ui/flex_fragment.hpp"

#include "cgpui/ui/element_layout_nodes.hpp"
#include "element_flex_axes_internal.hpp"
#include "element_flex_fragment_split_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui {

Result<std::vector<FlexFragment>> flex_fragments(const FlexElement& root, float extent, float first,
                                                std::span<const FlexBreakpoint> points) {
  const auto bounds = root.layout_bounds();
  const auto* css = root.css_style();
  if (!css || !bounds)
    return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid Flex layout or fragmentainer"});
  const auto axes = flex_detail::axes(*css);
  const auto block = axes.main.inline_axis ? axes.cross : axes.main;
  const bool reverse = block.reversed != block.flow_reversed;
  const auto measure = flex_detail::fragment_extent(root, *bounds, block.horizontal, reverse);
  return flex_detail::split_fragments(*bounds, block.horizontal, reverse, measure, extent, first, points);
}

Result<std::vector<FlexFragment>> flex_detail::split_fragments(
    Rect bounds, bool horizontal, bool reverse, FragmentMeasure measure, float extent, float first,
    std::span<const FlexBreakpoint> points) {
  if (!std::isfinite(extent) || !(extent > 0 && first >= 0 && first <= extent))
    return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid Flex fragmentainer"});
  const float box = horizontal ? bounds.size.width : bounds.size.height;
  const auto [total, first_item_end] = measure;
  if (!(total >= 0) || !std::isfinite(total))
    return std::unexpected(Error{ErrorCode::invalid_argument, "Non-finite Flex fragment size"});
  float previous = 0;
  for (const auto& point : points) {
    if (!(point.offset > previous && point.gutter >= 0 && point.offset + point.gutter < total))
      return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid Flex break opportunity"});
    previous = point.offset + point.gutter;
  }
  if (first == extent) first = std::max(1.f, extent);
  extent = std::max(1.f, extent);
  float start = 0;
  std::size_t next = 0;
  std::vector<FlexFragment> fragments;
  do {
    const float room = fragments.empty() ? first : extent;
    const float limit = std::min(start + room, total);
    const FlexBreakpoint* preferred = nullptr;
    const FlexBreakpoint* fallback = nullptr;
    while (next < points.size() && points[next].offset <= start) ++next;
    for (auto i = next; i < points.size() && points[i].offset <= limit; ++i) {
      const auto& point = points[i];
      fallback = &point;
      if (point.rule != FlexBreak::avoid) preferred = &point;
      if (point.rule == FlexBreak::force) break;
    }
    const bool forced = preferred && preferred->rule == FlexBreak::force;
    float end = limit, resume = limit;
    // Flexbox §10: if no item fits below preceding content, retry at
    // the top of the next page, without consuming or slicing the item.
    if (!forced && room < extent && limit < total && first_item_end && *first_item_end > room) {
      end = resume = start;
    } else if (forced || limit < total) {
      if (!preferred && fallback && room == extent) preferred = fallback;
      if (preferred) {
        end = preferred->offset;
        resume = end + preferred->gutter;
      } else if (room == 0 || (room < extent && fallback)) {
        end = resume = start;
      }
    }
    if (fragments.size() >= 65536 || (resume <= start && start < total && room == extent))
      return std::unexpected(Error{ErrorCode::invalid_argument, "Too many Flex fragments"});
    Rect clip = bounds;
    const auto offset = reverse ? box - end : start;
    if (horizontal) {
      clip.origin.x += offset;
      clip.size.width = end - start;
    } else {
      clip.origin.y += offset;
      clip.size.height = end - start;
    }
    fragments.push_back({clip, start, total - resume, forced});
    start = resume;
  } while (start < total);
  return fragments;
}

} // namespace cgpui
