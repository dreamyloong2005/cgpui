#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/flex_fragment_paint.hpp"
#include "cgpui/ui/paint.hpp"

#include <stdexcept>

namespace flex_fragment_checks {

inline void reorder() {
  using namespace cgpui;
  FlexElement root(FlexStyle{.direction=FlexFlow::column});
  auto a = std::make_unique<FixedSizeElement>(Size{40, 20});
  a->set_grid_placement(GridPlacement{.breaks={.after=GridBreak::page}});
  root.append_child(std::move(a));
  root.append_child(std::make_unique<FixedSizeElement>(Size{40, 30}));
  const auto check = [&](bool last) {
    (void)root.layout({});
    root.offset_layout({3, 5});
    const auto flow = flex_fragment_flow(root, 50, 50).value();
    if (flow.page_count != (last ? 1u : 2u) || (flow.after == FlexBreak::force) != last)
      throw std::runtime_error("wrong propagated break after relayout or translation");
  };
  const auto stale = [&] {
    PaintList list;
    const auto plan = root.fragment_breaks();
    const auto flow = flex_fragment_flow(root, 50, 50);
    const auto paint = paint_flex_fragment(root, list, {{}, {40, 50}}, 50, 0);
    if (plan || flow || paint || !list.commands().empty())
      throw std::runtime_error("reordered items reused stale fragment slots");
  };
  check(false);
  auto removed = root.remove_child(0);
  root.append_child(std::move(removed)); // Same identities and count, different source order.
  stale();
  check(true);
  root.children()[1]->set_flex_item({.order=-1});
  stale();
  check(false);
  root.set_css_style({.direction=FlexFlow::column, .legacy_box=true});
  check(true); // Legacy flex ignores the modern order.
  root.children()[0]->set_flex_item({.box_ordinal_group=2});
  stale();
  check(false);
}

} // namespace flex_fragment_checks
