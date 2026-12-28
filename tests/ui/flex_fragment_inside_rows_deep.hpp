#pragma once

#include "flex_fragment_inside.hpp"

namespace flex_fragment_checks {

inline void independent_cuts() {
  FlexElement root(FlexStyle{.wrap=FlexWrap::wrap, .row_gap=4});
  root.set_box_style(Style{}.with_preferred_size({100, 64}));
  for (int i = 0; i < 2; ++i) {
    auto item = std::make_unique<FlexElement>(FlexStyle{.direction=FlexFlow::column, .row_gap=5});
    item->set_box_style(Style{}.with_preferred_size({50, 45}));
    item->append_child(swatch({50, i ? 10.f : 20.f}, 1+i*2));
    item->append_child(swatch({50, i ? 30.f : 20.f}, 2+i*2));
    item->children()[0]->set_grid_placement(GridPlacement{.breaks={.after=GridBreak::page}});
    root.append_child(std::move(item));
  }
  root.append_child(swatch({100, 15}, 5));
  (void)root.layout({});
  const auto flow = flex_fragment_flow(root, 64, 64).value();
  if (flow.page_count != 2 || flow.runs.size() != 3 ||
      flow.runs[0].fragments.size() != 2 || flow.runs[1].fragments.size() != 2 ||
      flow.runs[0].fragments[1].block_offset != 25 || flow.runs[1].fragments[1].block_offset != 15 ||
      flow.runs[2].first_page != 1 || flow.runs[2].first_offset != 34)
    throw std::runtime_error("different in-row breaks must join at the longer continuation");
  PaintList list;
  paint_flex_fragment(root, list, {{}, {100, 64}}, 64, 1).value();
  for (int y = 0; y < 64; ++y) {
    const int tail = y >= 34 && y < 49 ? 5 : 0;
    if (sample(list, {5, y+.5f}) != (y < 20 ? 2 : tail) ||
        sample(list, {55, y+.5f}) != (y < 30 ? 4 : tail))
      throw std::runtime_error("independent continuations overlap each other or the next line");
  }
}

inline void inside_singleton_line() {
  FlexElement root(FlexStyle{.direction=FlexFlow::column});
  root.set_box_style(Style{}.with_preferred_size({100, 64}));
  auto wrapped = std::make_unique<FlexElement>(FlexStyle{.wrap=FlexWrap::wrap, .row_gap=4});
  wrapped->set_box_style(Style{}.with_preferred_size({100, 64}));
  auto split = split_item();
  split->set_box_style(Style{}.with_preferred_size({100, 45}));
  split->children()[0]->set_grid_placement(GridPlacement{.breaks={.after=GridBreak::page}});
  wrapped->append_child(std::move(split));
  wrapped->append_child(swatch({50, 15}, 3));
  wrapped->append_child(swatch({50, 15}, 4));
  root.append_child(std::move(wrapped));
  (void)root.layout({});
  const auto flow = flex_fragment_flow(root, 64, 64).value();
  if (flow.page_count != 2 || flow.runs.size() != 1 || flow.runs.front().fragments.size() != 2 ||
      flow.runs.front().fragments[1].block_offset != 25 ||
      !flow.runs.front().fragments.front().forced_after)
    throw std::runtime_error("a multi-item second line suppressed the first line's serial break");
}

inline void shorter_continuation(Overflow overflow) {
  FlexElement root(FlexStyle{.wrap=FlexWrap::wrap, .align_items=FlexAlign::flex_start, .row_gap=4});
  auto style = Style{}.with_preferred_size({100, 89});
  style.overflow = overflow;
  root.set_box_style(style);
  auto split = split_item();
  split->children()[0]->set_grid_placement(GridPlacement{.breaks={.after=GridBreak::page}});
  root.append_child(std::move(split));
  root.append_child(swatch({50, 70}, 3));
  root.append_child(swatch({100, 15}, 4));
  (void)root.layout({});
  const auto flow = flex_fragment_flow(root, 89, 89).value();
  if (flow.page_count != 2 || flow.runs.size() != 3 || flow.runs[0].fragments.size() != 2 ||
      flow.runs[0].fragments.back().clip.size.height != 20 || flow.runs.back().first_offset != 24)
    throw std::runtime_error("a finished taller sibling stretched the shorter item's continuation");
  PaintList list;
  paint_flex_fragment(root, list, {{}, {100, 89}}, 89, 1).value();
  for (int y = 0; y < 89; ++y) {
    const int tail = y >= 24 && y < 39 ? 4 : 0;
    if (sample(list, {5, y+.5f}) != (y < 20 ? 2 : tail) || sample(list, {55, y+.5f}) != tail)
      throw std::runtime_error("wrong second-page pixels after clipping shorter continuation");
  }
}

} // namespace flex_fragment_checks
