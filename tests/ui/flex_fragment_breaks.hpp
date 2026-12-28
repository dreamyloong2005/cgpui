#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"

#include <stdexcept>

namespace flex_fragment_checks {

inline void mixed_alignment() {
  using namespace cgpui;
  FlexElement root(FlexStyle{.wrap=FlexWrap::wrap, .align_items=FlexAlign::flex_end});
  root.set_box_style(Style{}.with_preferred_size({100, 60}));
  auto low = std::make_unique<FixedSizeElement>(Size{50, 10});
  low->set_grid_placement(GridPlacement{.breaks={.before=GridBreak::force}});
  root.append_child(std::move(low));
  root.append_child(std::make_unique<FixedSizeElement>(Size{50, 40}));
  root.append_child(std::make_unique<FixedSizeElement>(Size{100, 20}));
  (void)root.layout({});
  if (root.children()[0]->layout_bounds()->origin.y != 30)
    throw std::runtime_error("expected bottom-aligned item in first row");
  const auto b = root.fragment_breaks().value();
  if (b.before != FlexBreak::force || b.after != FlexBreak::automatic || b.points.size() != 1 || b.points[0].offset != 40 ||
      b.points[0].rule != FlexBreak::automatic)
    throw std::runtime_error("break before short item must propagate from entire first row");
}

// The first DOM item moves to the last row/slot. Its break-after must
// propagate out, not force a break before it (Flexbox §10).
inline void last_break(bool column) {
  using namespace cgpui;
  FlexStyle style{.direction=column ? FlexFlow::column : FlexFlow::row,
                  .wrap=column ? FlexWrap::nowrap : FlexWrap::wrap};
  FlexElement root(style);
  root.set_box_style(Style{}.with_preferred_size({100, column ? 32.f : 64.f}));
  auto last = std::make_unique<FixedSizeElement>(Size{100, 32});
  last->set_grid_placement(GridPlacement{.breaks={.after=GridBreak::force}});
  root.append_child(std::move(last));
  auto first = std::make_unique<FixedSizeElement>(Size{100, column ? 0.f : 32.f});
  first->set_flex_item(FlexItem{.order=-1});
  root.append_child(std::move(first));
  (void)root.layout({});
  const auto breaks = root.fragment_breaks().value();
  if (breaks.after != FlexBreak::force || breaks.before != FlexBreak::automatic ||
      breaks.points.size() != (column ? 0u : 1u) ||
      (!breaks.points.empty() && breaks.points[0].rule != FlexBreak::automatic))
    throw std::runtime_error("wrong propagation after order-modified last flex item");
  const auto parts = flex_fragments(root, 100, 100, breaks.points).value();
  if (parts.size() != 1 || parts.front().forced_after)
    throw std::runtime_error("last item's break-after split its own container");
}

} // namespace flex_fragment_checks
