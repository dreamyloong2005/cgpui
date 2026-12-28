#pragma once

#include "flex_fragment_inside.hpp"

namespace flex_fragment_checks {

// One outer column contains an independently fragmented row followed
// by a footer. A break inside the row must not defer the other column.
inline void nested_wrap(bool reverse, bool defer) {
  FlexElement root(FlexStyle{.direction=reverse ? FlexFlow::column_reverse : FlexFlow::column,
                             .wrap=FlexWrap::wrap, .row_gap=4});
  root.set_box_style(Style{}.with_preferred_size({200, 64}));
  auto row = std::make_unique<FlexElement>(FlexStyle{});
  row->set_box_style(Style{}.with_preferred_size({100, 45}));
  auto split = split_item();
  split->children()[0]->set_grid_placement(GridPlacement{.breaks={.after=GridBreak::page}});
  row->append_child(std::move(split));
  row->append_child(swatch({50, 45}, 3));
  if (reverse) root.append_child(swatch({100, 15}, 4));
  root.append_child(std::move(row));
  if (!reverse) root.append_child(swatch({100, 15}, 4));
  root.append_child(swatch({100, 64}, 5));
  if (defer)
    root.children()[0]->set_grid_placement(GridPlacement{.breaks={.after=GridBreak::page}});
  (void)root.layout({});
  root.offset_layout({11, 3});
  const auto flow = flex_fragment_flow(root, 64, 64).value();
  if (flow.page_count != (defer ? 3u : 2u) || flow.runs.size() != 3 ||
      !flow.runs[0].nested || flow.runs[1].first_offset != (defer ? 0 : 24) ||
      flow.runs[1].first_page != flow.page_count-1 || flow.runs[2].fragments.size() != 1)
    throw std::runtime_error("parallel inner flow lost inside a wrapped column");
  for (std::size_t i = 0; i < flow.page_count; ++i) {
    PaintList list;
    paint_flex_fragment(root, list, {{2, 5}, {200, 64}}, 64, i).value();
    for (int y = 0; y < 64; ++y) {
      const int start = defer ? 0 : 24;
      const int tail = i == flow.page_count-1 && y >= start && y < start+15 ? 4 : 0;
      if (sample(list, {27, 5.5f+y}) != (i < 2 && y < 20 ? int(i)+1 : tail) ||
          sample(list, {77, 5.5f+y}) != (!i && y < 45 ? 3 : tail) ||
          sample(list, {127, 5.5f+y}) != (!i ? 5 : 0))
        throw std::runtime_error("wrapped nested run drew outside its own column or sheet");
    }
  }
}

inline void nested_wraps() {
  for (bool reverse : {false, true})
    for (bool defer : {false, true}) nested_wrap(reverse, defer);
}

} // namespace flex_fragment_checks
