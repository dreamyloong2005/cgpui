#include "element_flex_fragment_rows_internal.hpp"

#include "element_flex_fragment_split_internal.hpp"
#include "element_flex_fragment_nested_internal.hpp"

#include <algorithm>
#include <span>
#include <utility>

namespace cgpui::flex_detail {
namespace {

struct RowSpace {
  const FlexElement& root;
  Rect bounds;
  bool horizontal, reverse;
  float extent;
  float length(Rect r) const { return horizontal ? r.size.width : r.size.height; }

  Result<std::vector<FlexFragment>> split(const FlexRowBreaks& row, FlexColumnBreaks& item,
                                         float room) const {
    auto& points = item.points;
    // Once a taller sibling finishes, its extra height is not a part
    // of this item's continuation. Do retain visible in-flow overflow.
    float end = row.end;
    if (!points.empty()) {
      const auto area = fragment_extent(root, bounds, horizontal, reverse, item.children, false);
      if (area.first_item_end) end = std::clamp(area.total, row.start, row.end);
    }
    Rect source = bounds;
    auto& origin = horizontal ? source.origin.x : source.origin.y;
    origin += reverse ? length(bounds)-end : row.start;
    const float size = end-row.start;
    (horizontal ? source.size.width : source.size.height) = size;
    std::erase_if(points, [&](const auto& p) {
      return p.offset <= row.start || p.offset + p.gutter >= end;
    });
    for (auto& p : points) p.offset -= row.start;
    auto parts = split_fragments(source, horizontal, reverse, {size, {}}, extent, room, points);
    if (parts) for (auto& part : *parts) part.block_offset += row.start;
    return parts;
  }
};

} // namespace

Result<FlexFragmentFlow> fragment_rows(const FlexElement& root, FlexBreakPlan& plan, Rect bounds, Axis block,
                                        float extent, float first, GridFragmentainer host) {
  if (first == extent) first = std::max(1.f, extent);
  extent = std::max(1.f, extent);
  const RowSpace space{root, bounds, block.horizontal, block.reversed != block.flow_reversed, extent};
  FlexFragmentFlow flow{plan.before, plan.after};
  auto& rows = plan.rows;
  std::vector<float> through(rows.size());
  // Prefer moving an avoid-connected group together, if it fits a page.
  for (auto i = rows.size(); i--;) {
    through[i] = i+1 < rows.size() && rows[i+1].before == FlexBreak::avoid ? through[i+1] : rows[i].end;
  }
  using Cursor = std::pair<std::size_t, float>; // page, occupied block size
  Cursor at{};
  for (std::size_t i = 0; i < rows.size(); ++i) {
    auto& row = rows[i];
    const float gap = i ? std::max(0.f, row.start - rows[i-1].end) : 0;
    const float room = (at.first ? extent : first) - at.second;
    const float end = through[i]-row.start <= extent ? through[i] : row.end;
    if (row.before == FlexBreak::force || (room < extent && end-row.start+gap > room)) {
      if (i && row.before == FlexBreak::force) {
        for (auto& p : std::span(flow.runs).last(rows[i-1].items.size()))
          if (p.first_page+p.fragments.size() == at.first+1) p.fragments.back().forced_after = true;
      }
      at = {at.first+1, 0};
    } else at.second += gap;
    // Every item starts with the same available area; a forced break
    // advances only that item. The following line waits for the last one.
    const float available = (at.first ? extent : first) - at.second;
    Cursor joined{at.first, at.second+std::min(row.end-row.start, available)};
    for (auto& item : row.items) {
      auto& run = flow.runs.emplace_back();
      run.first_offset = at.second;
      auto parts = item.nested_start
          ? nested_fragments(root, row, item, block, extent, available, host, run)
          : space.split(row, item, available);
      if (!parts) return std::unexpected(parts.error());
      const auto last = at.first + parts->size()-1;
      if (last >= 65536)
        return std::unexpected(Error{ErrorCode::invalid_argument, "Too many wrapped Flex fragments"});
      // The last clip must still paint the border box. Only the position
      // of the following row uses the negative end margin; do not carry
      // overlap back across a fragmentainer boundary.
      const auto overlap = item.nested_start ? std::min(0.f, item.nested_after) : 0.f;
      const auto used = space.length(parts->back().clip) + (last == at.first ? run.first_offset : 0);
      joined = std::max(joined, Cursor{last, std::max(0.f, used + overlap)});
      run.children = std::move(item.children);
      run.fragments = std::move(*parts);
      run.first_page = at.first;
    }
    at = joined;
  }
  flow.page_count = at.first+1;
  return flow;
}

} // namespace cgpui::flex_detail
