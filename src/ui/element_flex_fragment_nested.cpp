#include "element_flex_fragment_nested_internal.hpp"
#include "element_flex_fragment_context_internal.hpp"

#include "cgpui/ui/element_layout_nodes.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace cgpui::flex_detail {

Result<std::vector<FlexFragment>> nested_fragments(
    const FlexElement& root, const FlexRowBreaks& row, const FlexColumnBreaks& item,
    Axis block, float extent, float available, GridFragmentainer host, FlexFragmentRun& run) {
  const auto& node = *root.children()[item.children.front()];
  const auto& child = static_cast<const FlexElement&>(node);
  const bool horizontal = block.horizontal;
  const bool reverse = block.reversed != block.flow_reversed;
  const auto length = [horizontal](Rect r) { return horizontal ? r.size.width : r.size.height; };
  // A negative start margin can put this child before the row's
  // margin edge. Reclaim only space already used on this sheet.
  const float overlap = std::clamp(row.start - *item.nested_start, 0.f, run.first_offset);
  const float begin = row.start - overlap;
  run.first_offset -= overlap;
  available = std::min(extent, available + overlap);
  run.nested_inset = std::clamp(*item.nested_start - begin, 0.f, available);
  auto inner = flex_fragment_flow(child, extent, available - run.nested_inset, host, reverse);
  if (!inner) return std::unexpected(inner.error());
  std::vector<float> used(inner->page_count);
  std::vector<bool> forced(inner->page_count);
  for (const auto& sub : inner->runs) {
    for (std::size_t i = 0; i < sub.fragments.size(); ++i) {
      const auto page = sub.first_page+i;
      const auto& part = sub.fragments[i];
      used[page] = std::max(used[page], length(part.clip) + (i ? 0 : sub.first_offset));
      if (part.forced_after) forced[page] = true;
    }
  }
  used.front() += run.nested_inset;
  // Consume the final margin and container edge once, after all columns
  // finish. Padding can itself continue onto an otherwise empty sheet.
  float trailing = std::max(0.f, item.nested_after);
  const float room = std::max(0.f, (used.size() == 1 ? available : extent) - used.back());
  const float take = std::min(room, trailing);
  used.back() += take;
  trailing -= take;
  while (trailing > 0) {
    if (used.size() >= 65536)
      return std::unexpected(Error{ErrorCode::invalid_argument, "Too many nested Flex fragments"});
    const auto size = std::min(extent, trailing);
    used.push_back(size);
    forced.push_back(false);
    trailing -= size;
  }
  const auto bounds = *root.layout_bounds();
  const float end = std::accumulate(used.begin(), used.end(), begin);
  if (!std::isfinite(end))
    return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid nested Flex fragment size"});
  std::vector<FlexFragment> parts;
  float offset = begin;
  for (std::size_t i = 0; i < used.size(); ++i) {
    auto clip = bounds;
    const auto start = reverse ? length(bounds) - offset - used[i] : offset;
    (horizontal ? clip.origin.x : clip.origin.y) += start;
    (horizontal ? clip.size.width : clip.size.height) = used[i];
    const auto next = offset + used[i];
    parts.push_back({clip, offset, end-next, forced[i]});
    offset = next;
  }
  run.nested = std::make_shared<FlexFragmentFlow>(std::move(*inner));
  return parts;
}

} // namespace cgpui::flex_detail
