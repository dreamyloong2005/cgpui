#pragma once

#include "flex_fragment_paint_axes.hpp"

namespace flex_fragment_checks {

inline std::unique_ptr<FlexElement> split_item() {
  auto item = std::make_unique<FlexElement>(FlexStyle{.direction=FlexFlow::column, .row_gap=5});
  item->set_box_style(Style{}.with_preferred_size({50, 45}));
  item->append_child(swatch({50, 20}, 1));
  item->append_child(swatch({50, 20}, 2));
  return item;
}

inline void inside_row() {
  FlexElement root(FlexStyle{});
  root.set_box_style(Style{}.with_preferred_size({100, 45}));
  auto left = split_item();
  left->children()[0]->set_grid_placement(GridPlacement{.breaks={.after=GridBreak::page}});
  root.append_child(std::move(left));
  root.append_child(swatch({50, 45}, 3));
  (void)root.layout({});
  root.offset_layout({10, 7});
  const auto flow = flex_fragment_flow(root, 45, 45).value();
  if (flow.page_count != 2 || flow.runs.size() != 2 || flow.runs[0].fragments.size() != 2 ||
      !flow.runs[0].fragments[0].forced_after || flow.runs[0].fragments[1].block_offset != 25 ||
      flow.runs[1].fragments.size() != 1 || flow.after != FlexBreak::automatic)
    throw std::runtime_error("internal forced break lost in row or applied to sibling");
  for (std::size_t page = 0; page < 2; ++page) {
    PaintList list;
    paint_flex_fragment(root, list, {{}, {100, 45}}, 45, page).value();
    for (int y = 0; y < 45; ++y) {
      if (sample(list, {5, y+.5f}) != (y < 20 ? (page ? 2 : 1) : 0) ||
          sample(list, {55, y+.5f}) != (page ? 0 : 3))
        throw std::runtime_error("forced continuation misplaced the following item or repeated its sibling");
    }
  }
  if (flex_fragment_flow(root, 45, 45, GridFragmentainer::column)->page_count != 1)
    throw std::runtime_error("nested page break split a multicolumn fragment");
}

inline void inside_column() {
  FlexElement root(FlexStyle{.direction=FlexFlow::column});
  root.set_box_style(Style{}.with_preferred_size({50, 55}));
  root.append_child(swatch({50, 10}, 3));
  auto item = split_item();
  auto& inner = *item;
  root.append_child(std::move(item));
  const auto check = [&](GridFragmentainer host, float restart, bool forced) {
    (void)root.layout({});
    const auto flow = flex_fragment_flow(root, 45, 35, host).value();
    if (flow.runs.size() != 1 || flow.runs[0].fragments.size() != 2)
      throw std::runtime_error("wrong nested column run count");
    const auto& parts = flow.runs.front().fragments;
    if (flow.page_count != 2 || parts.front().forced_after != forced || parts[1].block_offset != restart)
      throw std::runtime_error("wrong nested automatic, avoided or forced opportunity");
  };
  check(GridFragmentainer::page, 35, false);
  inner.set_grid_placement(GridPlacement{.breaks={.inside=GridBreak::avoid_page}});
  check(GridFragmentainer::page, 10, false);
  check(GridFragmentainer::column, 35, false);
  inner.children()[1]->set_grid_placement(GridPlacement{.breaks={.before=GridBreak::page}});
  check(GridFragmentainer::page, 35, true);
}

} // namespace flex_fragment_checks
