#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/element_style_nodes.hpp"
#include "cgpui/ui/flex_scroll.hpp"

#include <stdexcept>

namespace scroll_cases {
using namespace cgpui;

// Reverse either the item order or the line order. The content exceeds
// the available area by 10px; both items must remain reachable.
inline void safe_origin(bool horizontal, bool lines, bool rtl, FlexAlign align) {
  FlexStyle style;
  style.rtl = rtl;
  if (lines) {
    style.direction = horizontal ? FlexFlow::column : FlexFlow::row;
    style.wrap = FlexWrap::wrap_reverse;
    style.align_content = align;
    style.safe_content = true;
  } else {
    style.direction = horizontal ? FlexFlow::row_reverse : FlexFlow::column_reverse;
    style.justify_content = align;
    style.safe_justify = true;
  }
  FlexElement root(style);
  for (int i = 0; i < 2; ++i)
    root.append_child(std::make_unique<StyledElement>(Style{.min_size={50, 50}}));
  const bool negative = !horizontal || !rtl;
  auto verify = [&](float viewport, float first, float extra) {
    auto box = root.box_style();
    box.preferred_size = horizontal ? Size{viewport,50} : Size{50,viewport};
    root.set_box_style(box);
    (void)root.layout({});
    const auto pos = root.children()[0]->layout_bounds()->origin;
    const auto scroll = flex_scroll_metrics(root).value();
    const auto from = horizontal ? scroll.min_offset.x : scroll.min_offset.y;
    const auto to = horizontal ? scroll.max_offset.x : scroll.max_offset.y;
    if ((horizontal ? pos.x : pos.y) != first || from != (negative ? -extra : 0) ||
        to != (negative ? 0 : extra))
      throw std::runtime_error("safe distribution must preserve reversed scroll origin");
  };
  verify(90, negative ? 50 : -10, 0); // Non-scrollable: logical start.
  Style hidden;
  hidden.overflow = Overflow::hidden;
  root.set_box_style(hidden);
  verify(90, negative ? 40 : 0, 10);
  root.set_grid_placement({.scrollable_x=!horizontal, .scrollable_y=horizontal});
  verify(90, negative ? 50 : -10, 0); // Clipped on this axis, not scrollable.
  root.set_box_style({});
  root.set_grid_placement({.scrollable_x=horizontal, .scrollable_y=!horizontal});
  verify(90, negative ? 40 : 0, 10);
  if (align == FlexAlign::center) {
    verify(120, negative ? 60 : 10, 0);
    style.safe_justify = style.safe_content = false;
    root.set_css_style(style);
    verify(90, negative ? 45 : -5, 5);
  }
}

inline void safe_distribution() {
  for (bool horizontal : {false, true})
    for (bool lines : {false, true})
      for (bool rtl : {false, true})
        for (auto align : {FlexAlign::center, FlexAlign::flex_start, FlexAlign::end})
          safe_origin(horizontal, lines, rtl, align);
}
} // namespace scroll_cases
