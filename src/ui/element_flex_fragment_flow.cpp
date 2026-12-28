#include "cgpui/ui/flex_fragment_flow.hpp"

#include "cgpui/ui/element_layout_nodes.hpp"
#include "element_flex_fragment_context_internal.hpp"
#include "element_flex_fragment_rows_internal.hpp"
#include "element_flex_fragment_split_internal.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cgpui {

Result<FlexFragmentFlow> flex_detail::flex_fragment_flow(
    const FlexElement& root, float extent, float first, GridFragmentainer host, bool reverse) {
  if (!std::isfinite(extent) || !(extent > 0 && first >= 0 && first <= extent))
    return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid Flex fragmentainer"});
  const auto bounds = *root.layout_bounds();
  const auto [main, cross] = flex_detail::axes(*root.css_style());
  auto block = main.inline_axis ? cross : main;
  block.flow_reversed = block.reversed != reverse;
  auto plan = FragmentContext::plan(root, host, block);
  if (!plan) return std::unexpected(plan.error());
  if (!plan->rows.empty()) return flex_detail::fragment_rows(root, *plan, bounds, block, extent, first, host);
  FlexFragmentFlow flow{plan->before, plan->after};
  if (plan->columns.empty()) {
    const auto area = fragment_extent(root, bounds, block.horizontal, reverse);
    auto parts = split_fragments(bounds, block.horizontal, reverse, area, extent, first, plan->points);
    if (!parts) return std::unexpected(parts.error());
    flow.page_count = parts->size();
    flow.runs.push_back({{}, std::move(*parts)});
    return flow;
  }
  for (std::size_t c = 0; c < plan->columns.size(); ++c) {
    auto& column = plan->columns[c];
    const bool skip = (block.flow_reversed ? column.after : column.before) == FlexBreak::force;
    const bool stop = (block.flow_reversed ? column.before : column.after) == FlexBreak::force;
    if (!plan->column_rows.empty() && !plan->column_rows[c].empty()) {
      FlexBreakPlan local{column.before, column.after};
      local.rows = std::move(plan->column_rows[c]);
      if (skip) local.rows.front().before = FlexBreak::force;
      auto group = flex_detail::fragment_rows(root, local, bounds, block, extent, first, host);
      if (!group) return std::unexpected(group.error());
      flow.page_count = std::max(flow.page_count, group->page_count);
      for (auto& run : group->runs) {
        if (stop && run.first_page+run.fragments.size() == group->page_count)
          run.fragments.back().forced_after = true;
        flow.runs.push_back(std::move(run));
      }
      continue;
    }
    // A split item in a single row must not carry its taller sibling's
    // empty space onto the next sheet. Independent columns still span
    // the available block extent, as do the unsplit items in the row.
    const bool item = main.inline_axis && !column.points.empty();
    const auto measure = flex_detail::fragment_extent(root, bounds, block.horizontal, reverse, column.children, !item);
    if (item) std::erase_if(column.points, [&](const auto& p) {
      return p.offset + p.gutter >= measure.total;
    });
    // An interior line edge can be forced even when its first item starts
    // exactly at zero. Leave the first page empty only in that parallel flow.
    auto parts = flex_detail::split_fragments(bounds, block.horizontal, reverse, measure,
                                              extent, skip ? 0 : first, column.points);
    if (!parts) return std::unexpected(parts.error());
    if (skip) parts->front().forced_after = true;
    if (stop) parts->back().forced_after = true;
    flow.page_count = std::max(flow.page_count, parts->size());
    flow.runs.push_back({std::move(column.children), std::move(*parts), column.before, column.after});
  }
  return flow;
}

} // namespace cgpui
