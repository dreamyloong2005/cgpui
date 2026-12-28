#include "cgpui/ui/element_layout_nodes.hpp"
#include "element_flex_axes_internal.hpp"
#include "element_flex_break_bands_internal.hpp"
#include "element_flex_break_inside_internal.hpp"
#include "element_flex_break_rows_internal.hpp"
#include "element_flex_fragment_context_internal.hpp"
#include "element_flex_fragment_extent_internal.hpp"
#include "element_grid_breaks_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui {

Result<FlexBreakPlan> FlexElement::fragment_breaks(GridFragmentainer host) const {
  if (!css_ || !layout_bounds())
    return std::unexpected(Error{ErrorCode::invalid_argument, "CSS Flex layout required before pagination"});
  const auto [main, cross] = flex_detail::axes(*css_);
  return flex_detail::FragmentContext::plan(*this, host, main.inline_axis ? cross : main);
}

Result<FlexBreakPlan> flex_detail::FragmentContext::plan(const FlexElement& root, GridFragmentainer host,
                                                       Axis block) {
  const auto bounds = root.layout_bounds();
  const auto [main, cross] = axes(*root.css_style());
  const auto& outer = root.grid_placement().breaks;
  FlexBreakPlan plan{flex_detail::break_rule(outer.before, host), flex_detail::break_rule(outer.after, host), {}};
  const auto inside = grid_detail::avoid_inside(outer, host) ? FlexBreak::avoid : FlexBreak::automatic;
  auto groups = flex_detail::break_bands(root, block.horizontal, host,
      [](const FlexElement& node) -> const auto& { return node.fragment_slots_; });
  if (!groups) return std::unexpected(groups.error());
  auto& [bands, starts, sources, interior, parallel] = *groups;
  if (bands.empty()) return plan;
  // §10 propagates in order-modified document order, even when the
  // physical block flow visits the resulting bands in the opposite order.
  plan.before = flex_detail::combine_edge(root, plan.before, bands.front().before);
  plan.after = flex_detail::combine_edge(root, plan.after, bands.back().after);
  const bool reversed = block.reversed != block.flow_reversed;
  const float border_size = block.horizontal ? bounds->size.width : bounds->size.height;
  const auto& layout = root.fragment_slots_;
  const auto local = main.inline_axis ? cross : main;
  const bool reflect = local.flow_reversed != block.flow_reversed;
  const auto mirrored = reflect ? opposed(layout, *groups, border_size) : FragmentSlots{};
  const auto& slots = reflect ? mirrored : layout;
  const auto project = [&](auto part, std::span<const std::size_t> children, auto& run,
                           std::size_t begin, std::size_t end) {
    const auto measure = flex_detail::fragment_extent(root, *bounds, block.horizontal, reversed, children);
    if (!std::isfinite(measure.total) || measure.total < 0) return false;
    flex_detail::project_breaks(part, slots, measure.total, block.flow_reversed, inside,
                                run.before, run.after, run.points);
    flex_detail::merge_inside(run.points, *groups, slots, begin, end, measure.total, inside);
    return true;
  };
  const std::span<const flex_detail::Band> all(bands);
  // In a single row, a forced break *inside* one item must not break
  // its siblings. Only the outer row edges are shared (Flexbox §10).
  const bool independent = std::find(parallel.begin(), parallel.end(), true) != parallel.end();
  const bool nested = starts.size() < 2 && independent;
  if (nested || (main.inline_axis && sources.size() > bands.size() &&
      std::any_of(interior.begin(), interior.end(), [](const auto& p) { return !p.empty(); }))) {
    if (nested || bands.size() > 1) {
      const auto measure = flex_detail::fragment_extent(root, *bounds, block.horizontal, reversed);
      if (!std::isfinite(measure.total) || measure.total < 0)
        return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid Flex row extent"});
      flex_detail::project_breaks(all, slots, measure.total, block.flow_reversed, inside,
                                  plan.before, plan.after, plan.points);
      flex_detail::project_rows(plan.rows, *groups, slots, measure.total, border_size,
                                block.flow_reversed, inside, all);
      return plan;
    }
    for (std::size_t i = 0; i < sources.size(); ++i) {
      auto& run = plan.columns.emplace_back();
      run.children.push_back(sources[i]);
      if (!project(all, run.children, run, i, i+1))
        return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid Flex item extent"});
    }
    return plan;
  }
  if (starts.size() < 2) {
    if (!project(all, {}, plan, 0, sources.size() == bands.size() ? sources.size() : 0))
      return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid fragment extent"});
    return plan;
  }
  if (independent) plan.column_rows.resize(starts.size());
  starts.push_back(bands.size());
  for (std::size_t i = 1; i < starts.size(); ++i) {
    auto& run = plan.columns.emplace_back();
    const auto begin = starts[i-1], end = starts[i];
    for (auto j = begin; j < end; ++j) run.children.push_back(sources[j]);
    // Only the outermost edges propagate to the container (§10).
    if (begin) run.before = bands[begin].before;
    if (end < bands.size()) run.after = bands[end-1].after;
    if (!project(all.subspan(begin, end-begin), run.children, run, begin, end))
      return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid Flex column extent"});
    if (independent && std::find(parallel.begin()+begin, parallel.begin()+end, true) != parallel.begin()+end) {
      const auto m = flex_detail::fragment_extent(root, *bounds, block.horizontal, reversed, run.children);
      flex_detail::project_rows(plan.column_rows[i-1], *groups, slots, m.total, border_size, block.flow_reversed,
                                inside, all.subspan(begin, end-begin), begin);
    }
  }
  return plan;
}

} // namespace cgpui
