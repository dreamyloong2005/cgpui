#include "element_grid_lanes_internal.hpp"
#include "element_grid_lane_distribution_internal.hpp"
#include "element_grid_layout_internal.hpp"

#include <algorithm>
#include <numeric>

namespace cgpui::grid_detail {
void align_stacking(GridLaneLayout& result, const GridTemplate& grid,
                    std::span<const GridLaneItem> items, GridLaneOptions options, float gap) {
  result.columns = options.columns;
  result.fill_reverse = options.fill_reverse;
  result.track_reverse = options.track_reverse;
  result.stacking_extent = options.stacking_extent.value_or(result.stacking_size);
  const auto distribution = logical_distribution(grid, !options.columns);
  result.stacking_start = stacking_origin(distribution, result.stacking_extent - result.stacking_size,
                                options.fill_reverse);
  const bool x = options.columns != (grid.writing_mode == GridWritingMode::horizontal_tb);
  const bool reverse = grid.axis_reversed(!options.columns);
  const auto alignment = [&](const GridLaneItem& item) {
    const auto& p = item.placement;
    const auto& m = p.auto_margins;
    const bool before = x ? m.left : m.top, after = x ? m.right : m.bottom;
    if (before && after) return GridAlign::center;
    if (before || after) return (reverse ? after : before) ? GridAlign::end : GridAlign::start;
    auto a = options.columns ? p.align_self : p.justify_self;
    if (a == GridAlign::automatic) a = options.columns ? grid.align_items : grid.justify_items;
    return logical_alignment(a, grid, p, !options.columns, options.fill_reverse);
  };
  // The common flow-aligned case needs neither a second sort nor
  // a per-track table of subsequent items.
  if (std::all_of(items.begin(), items.end(), [&](const auto& item) {
        const auto a = alignment(item);
        return a == GridAlign::normal || (a == GridAlign::stretch && !item.stacking_maximum);
      })) {
    for (std::size_t i = 0; i < items.size(); ++i) {
      auto& position = result.areas[i].stacking_offset;
      result.areas[i].stacking_size = positive(items[i].stacking_size);
      if (options.fill_reverse) position = result.stacking_size - position - positive(items[i].stacking_size);
      position += result.stacking_start;
    }
    return;
  }
  // §6.4: find the first later item sharing any track. Work in placement
  // coordinates so dense backfills participate and an alignment shift
  // never changes another item's alignment container.
  std::vector<std::size_t> order(items.size());
  std::iota(order.begin(), order.end(), 0);
  const auto position = [&](auto i) { return result.areas[i].stacking_offset; };
  std::stable_sort(order.begin(), order.end(), [&](auto a, auto b) {
    if (position(a) != position(b)) return position(a) < position(b);
    return items[a].placement.order < items[b].placement.order;
  });
  int count = 0;
  for (const auto& a : result.areas) count = std::max(count, a.track + a.span);
  // §6.4 now explicitly ends the last alignment container at the
  // outermost occupied edge. Earlier drafts left this edge unspecified.
  const bool trailing = options.last_edge == GridLaneLastEdge::content_box &&
                        distribution == GridDistribution::stretch;
  const float end = trailing ? std::max(result.stacking_size, result.stacking_extent)
                             : result.stacking_size;
  std::vector<float> next(count, end);
  for (auto it = order.rbegin(); it != order.rend(); ++it) {
    auto& area = result.areas[*it];
    float limit = end;
    for (int k = area.track; k < area.track + area.span; ++k) {
      limit = std::min(limit, next[k]);
      next[k] = area.stacking_offset - gap;
    }
    const auto& item = items[*it];
    const auto& m = item.placement.auto_margins;
    if (x ? m.left || m.right : m.top || m.bottom) limit = std::min(limit, result.stacking_size);
    const auto align = alignment(item);
    // Resolve explicit stretch only after finding the unaligned next
    // edge. Never let stretch change packing or another alignment area.
    float size = positive(item.stacking_size);
    if (align == GridAlign::stretch && item.stacking_maximum)
      size = std::max(size, std::min(*item.stacking_maximum, limit - area.stacking_offset));
    area.stacking_size = size;
    const float extra = positive(limit - area.stacking_offset - size);
    const float shift = offset(align, extra, {});
    if (options.fill_reverse) {
      const bool flow = align == GridAlign::normal || align == GridAlign::stretch;
      area.stacking_offset = result.stacking_size - area.stacking_offset - size -
                             (flow ? 0 : extra - shift);
    } else area.stacking_offset += shift;
    area.stacking_offset += result.stacking_start;
  }
}

} // namespace cgpui::grid_detail
