#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/flex_fragment_flow.hpp"

#include <stdexcept>

namespace flex_fragment_checks {

inline void nested() {
  using namespace cgpui;
  FlexElement outer(FlexStyle{});
  auto inner = std::make_unique<FlexElement>(FlexStyle{.direction=FlexFlow::column});
  auto item = std::make_unique<FixedSizeElement>(Size{40, 25});
  item->set_grid_placement(GridPlacement{.breaks={.before=GridBreak::page, .after=GridBreak::avoid_page}});
  inner->append_child(std::move(item));
  auto& child = *inner;
  outer.append_child(std::move(inner));
  (void)outer.layout({});
  const auto direct = child.fragment_breaks().value();
  if (direct.before != FlexBreak::force || direct.after != FlexBreak::avoid)
    throw std::runtime_error("direct break propagation failed on inner column");
  const auto page = outer.fragment_breaks().value();
  if (page.before != FlexBreak::force || page.after != FlexBreak::avoid)
    throw std::runtime_error("inner column edge breaks lost on parent flex row");
  const auto columns = outer.fragment_breaks(GridFragmentainer::column).value();
  if (columns.before != FlexBreak::automatic || columns.after != FlexBreak::automatic ||
      child.grid_placement().breaks.before != GridBreak::automatic)
    throw std::runtime_error("propagation changed the computed value or the wrong host");
  child.set_flex_item(FlexItem{.containment={.layout=true}});
  child.set_grid_placement(GridPlacement{.breaks={.before=GridBreak::avoid}});
  (void)outer.layout({});
  if (outer.fragment_breaks()->before != FlexBreak::avoid || child.fragment_breaks()->before != FlexBreak::avoid)
    throw std::runtime_error("forced break escaped layout containment");
  child.set_flex_item({});
  (void)outer.layout({});
  if (outer.fragment_breaks()->before != FlexBreak::force)
    throw std::runtime_error("nested force did not override the item's own avoidance");
  auto removed = child.remove_child(0);
  if (outer.fragment_breaks()) throw std::runtime_error("stale nested fragment identity");
  (void)outer.layout({});
  if (outer.fragment_breaks()->before != FlexBreak::avoid)
    throw std::runtime_error("empty nested flex retained the old propagated break");
}

inline void nested_flow() {
  using namespace cgpui;
  FlexElement outer(FlexStyle{.direction=FlexFlow::column, .row_gap=5});
  outer.set_box_style(Style{}.with_preferred_size({100, 75}));
  outer.append_child(std::make_unique<FixedSizeElement>(Size{100, 20}));
  auto middle = std::make_unique<FlexElement>(FlexStyle{});
  auto inner = std::make_unique<FlexElement>(FlexStyle{.direction=FlexFlow::column_reverse});
  inner->set_box_style(Style{}.with_preferred_size({100, 25}));
  auto item = std::make_unique<FixedSizeElement>(Size{50, 10});
  item->set_grid_placement(GridPlacement{.breaks={.before=GridBreak::column, .after=GridBreak::page}});
  inner->append_child(std::move(item));
  auto& leaf = *inner;
  inner->append_child(std::make_unique<FixedSizeElement>(Size{50, 15}));
  middle->append_child(std::move(inner));
  outer.append_child(std::move(middle));
  outer.append_child(std::make_unique<FixedSizeElement>(Size{100, 20}));
  (void)outer.layout({});
  const auto check = [&](GridFragmentainer host, float offset) {
    if (!offset) {
      const auto edges = outer.fragment_breaks(host).value();
      for (const auto& p : edges.points)
        if ((p.offset == 20 || p.offset == 50) && p.rule == FlexBreak::force)
          throw std::runtime_error("internal break escaped to a sibling edge");
      return;
    }
    const auto flow = flex_fragment_flow(outer, 75, 75, host).value();
    if (flow.runs.size() != 1 || flow.runs[0].fragments.size() != 2)
      throw std::runtime_error("expected one nested flow split into two fragments");
    const auto& parts = flow.runs.front().fragments;
    if (flow.before != FlexBreak::automatic || flow.after != FlexBreak::automatic ||
        flow.page_count != 2 || !parts.front().forced_after || parts.back().block_offset != offset)
      throw std::runtime_error("incorrect nested cut, sibling break leakage or gutter");
  };
  check(GridFragmentainer::column, 25);
  check(GridFragmentainer::page, 0); // Not the last item: keep the cut inside.
  leaf.children()[0]->set_flex_item(FlexItem{.order=1});
  (void)outer.layout({});
  check(GridFragmentainer::column, 0);
  check(GridFragmentainer::page, 55);
  // A column in vertical writing is a row in the page's block flow.
  leaf.set_css_style({.direction=FlexFlow::column, .writing_mode=FlexWritingMode::vertical_rl});
  (void)outer.layout({});
  check(GridFragmentainer::column, 25);
  check(GridFragmentainer::page, 55);
  check(GridFragmentainer::region, 0);
}

} // namespace flex_fragment_checks
