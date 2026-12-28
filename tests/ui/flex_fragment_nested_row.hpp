#pragma once

#include "flex_fragment_inside.hpp"

namespace flex_fragment_checks {

// The taller right sibling ends on the first page. Its extra height
// does not belong to the shorter left continuation. Nor does the
// independent column inherit the left item's forced break.
inline void nested_row(Overflow overflow) {
  FlexElement root(FlexStyle{.wrap=FlexWrap::wrap, .row_gap=4});
  root.set_box_style(Style{}.with_preferred_size({150, 89}));
  root.append_child(swatch({50, 70}, 5));
  auto pair = std::make_unique<FlexElement>(FlexStyle{.align_items=FlexAlign::flex_start});
  auto style = Style{}.with_preferred_size({100, 70});
  style.overflow = overflow;
  pair->set_box_style(style);
  auto split = split_item();
  split->children()[0]->set_grid_placement(GridPlacement{.breaks={.after=GridBreak::page}});
  pair->append_child(std::move(split));
  pair->append_child(swatch({50, 70}, 3));
  root.append_child(std::move(pair));
  root.append_child(swatch({150, 15}, 4));
  (void)root.layout({});
  root.offset_layout({21, 12});
  for (float first : {89.f, 75.f, 69.f}) {
    const auto start = first < 70 ? 1u : 0u;
    const auto flow = flex_fragment_flow(root, 89, first).value();
    if (flow.page_count != start+2 || flow.runs.size() != 3 ||
        flow.runs[2].first_offset != 24 || flow.runs[2].first_page != start+1 ||
        !flow.runs[1].nested || flow.runs[1].nested->runs.size() != 2)
      throw std::runtime_error("a taller item extended a different nested item's continuation");
    for (std::size_t i = 0; i < flow.page_count; ++i) {
      PaintList list;
      paint_flex_fragment(root, list, {{2, 4}, {150, 89}}, first, i).value();
      for (int y = 0; y < 89; ++y) {
        const auto at = y - (i ? 0 : 89-first);
        const bool here = i == start && at >= 0 && at < 70;
        const bool last = i == start+1;
        const auto tail = last && y >= 24 && y < 39 ? 4 : 0;
        const auto left = here && at < 20 ? 1 : last && y < 20 ? 2 : tail;
        if (sample(list, {27, 4.5f+y}) != (here ? 5 : tail) ||
            sample(list, {77, 4.5f+y}) != left ||
            sample(list, {127, 4.5f+y}) != (here ? 3 : tail))
          throw std::runtime_error("overlap or loss of inline position in nested item flow");
      }
    }
  }
}

} // namespace flex_fragment_checks
