#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/flex_fragment_flow.hpp"

#include <stdexcept>

namespace flex_fragment_checks {

inline void parallel() {
  using namespace cgpui;
  FlexElement root(FlexStyle{.direction=FlexFlow::column, .wrap=FlexWrap::wrap, .row_gap=5});
  root.set_box_style(Style{}.with_preferred_size({100, 85}));
  for (int i = 0; i < 4; ++i) {
    auto item = std::make_unique<FixedSizeElement>(Size{50, 40});
    if (i == 0) item->set_grid_placement(GridPlacement{.breaks={.after=GridBreak::page}});
    root.append_child(std::move(item));
  }
  (void)root.layout({});
  const auto plan = root.fragment_breaks();
  if (!plan) throw std::runtime_error(plan.error().message);
  if (!plan->points.empty() || plan->columns.size() != 2 ||
      plan->columns[0].points.size() != 1 || plan->columns[1].points.size() != 1 ||
      plan->columns[0].points[0].rule != FlexBreak::force ||
      plan->columns[1].points[0].rule != FlexBreak::automatic)
    throw std::runtime_error("forced break leaked to parallel column");
  root.offset_layout({7, 11});
  const auto pages = flex_fragment_flow(root, 85, 85).value();
  if (pages.runs.size() != 2 || pages.page_count != 2 ||
      pages.before != FlexBreak::automatic || pages.after != FlexBreak::automatic)
    throw std::runtime_error("interior break propagated to container");
  const auto& a = pages.runs[0];
  const auto& b = pages.runs[1];
  if (a.children != std::vector<std::size_t>{0, 1} || b.children != std::vector<std::size_t>{2, 3} ||
      a.fragments.size() != 2 || b.fragments.size() != 1 ||
      !a.fragments[0].forced_after || a.fragments[0].clip.size.height != 40 ||
      a.fragments[1].clip.origin.y != 56 || a.fragments[1].remaining != 0 ||
      b.fragments[0].clip.origin.y != 11 || b.fragments[0].clip.size.height != 85 ||
      root.children()[3]->layout_bounds()->origin.x != 57)
    throw std::runtime_error("wrong column membership, page clip or discarded gutter");
  if (flex_fragment_flow(root, 85, 85, GridFragmentainer::column)->page_count != 1 ||
      flex_fragment_flow(root, 85, 86))
    throw std::runtime_error("page-only break or invalid initial extent");
  const auto partial = flex_fragment_flow(root, 85, 39).value();
  if (partial.page_count != 3 || partial.runs.size() != 2 ||
      partial.runs[0].fragments.empty() || partial.runs[1].fragments.empty() ||
      partial.runs[0].fragments[0].clip.size.height != 0 ||
      partial.runs[1].fragments[0].clip.size.height != 0)
    throw std::runtime_error("first fragment must move when no item fits");
  root.children()[0]->set_flex_item(FlexItem{.order=1});
  (void)root.layout({});
  const auto moved = flex_fragment_flow(root, 85, 85).value();
  if (moved.after != FlexBreak::force || moved.runs.size() != 2 || moved.page_count != 1 ||
      moved.runs[1].children != std::vector<std::size_t>{3, 0})
    throw std::runtime_error("last break must propagate after reordering columns");
  root.children()[3]->set_grid_placement(GridPlacement{.breaks={.before=GridBreak::force}});
  (void)root.layout({});
  const auto edge = flex_fragment_flow(root, 85, 85).value();
  if (edge.before != FlexBreak::automatic || edge.runs.size() != 2 || edge.runs[0].fragments.size() != 1 ||
      edge.runs[1].fragments.size() != 2 || !edge.runs[1].fragments[0].forced_after ||
      edge.runs[1].fragments[0].clip.size.height != 0)
    throw std::runtime_error("break before second column must not defer first column");
  root.set_box_style(Style{}.with_preferred_size({100, 175}));
  (void)root.layout({});
  const auto wide = flex_fragment_flow(root, 175, 175).value();
  if (wide.runs.size() != 1 || wide.page_count != 2 || wide.runs[0].fragments.size() != 2 ||
      wide.runs[0].fragments[1].block_offset != 90)
    throw std::runtime_error("wrapped to single column left stale cuts");
}

} // namespace flex_fragment_checks
