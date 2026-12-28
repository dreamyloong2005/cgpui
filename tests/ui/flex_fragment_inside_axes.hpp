#pragma once

#include "flex_fragment_paint_axes.hpp"

namespace flex_fragment_checks {

inline void inside_axes() {
  using W = FlexWritingMode;
  for (auto outer : {W::vertical_rl, W::vertical_lr, W::sideways_rl, W::sideways_lr}) {
    for (auto child : {W::vertical_lr, W::vertical_rl}) for (bool reverse : {false, true}) {
      FlexElement root(FlexStyle{.direction=FlexFlow::column, .writing_mode=outer});
      root.set_box_style(Style{}.with_preferred_size({55, 50}));
      auto inner = std::make_unique<FlexElement>(FlexStyle{
          .direction=reverse ? FlexFlow::column_reverse : FlexFlow::column,
          .row_gap=5, .writing_mode=child});
      inner->set_box_style(Style{}.with_preferred_size({55, 50}));
      inner->append_child(swatch({15, 50}, 1));
      inner->append_child(swatch({35, 50}, 2));
      inner->children()[0]->set_grid_placement(GridPlacement{.breaks={.after=GridBreak::page}});
      root.append_child(std::move(inner));
      (void)root.layout({});
      root.offset_layout({17, 11});
      const bool right = outer == W::vertical_rl || outer == W::sideways_rl;
      const bool second = ((child == W::vertical_rl) != reverse) != right;
      const float first = second ? 35.f : 15.f;
      const auto deferred = flex_fragment_flow(root, 55, first-1).value();
      const auto exact = flex_fragment_flow(root, 55, first).value();
      if (deferred.runs.size() != 1 || deferred.runs[0].fragments.size() != 3 ||
          exact.runs.size() != 1 || exact.runs[0].fragments.size() != 2 ||
          deferred.page_count != 3 || deferred.runs[0].fragments[0].clip.size.width != 0 ||
          deferred.runs[0].fragments[1].block_offset != 0 || exact.page_count != 2 ||
          !exact.runs[0].fragments[0].forced_after || exact.runs[0].fragments[1].block_offset != first+5)
        throw std::runtime_error("wrong first fragment advancement near a reversed forced edge");
      const auto flow = flex_fragment_flow(root, 55, 55).value();
      if (flow.runs.size() != 1) throw std::runtime_error("expected a single nested flow");
      const auto& pages = flow.runs.front().fragments;
      if (pages.size() != 2 || !pages[0].forced_after || pages[0].clip.size.width != first ||
          pages[1].block_offset != first+5 || pages[1].clip.size.width != 50-first)
        throw std::runtime_error("reversed nested break cut the wrong side of the gutter");
      for (int page = 0; page < 2; ++page) {
        PaintList list;
        paint_flex_fragment(root, list, {{3, 7}, {55, 50}}, 55, page).value();
        const int color = second != (page != 0) ? 2 : 1;
        for (int x = 0; x < 55; ++x) {
          const int d = right ? 54-x : x;
          if (sample(list, {x+3.5f, 12}) != (d < (color == 1 ? 15 : 35) ? color : 0))
            throw std::runtime_error("wrong page ink after opposite-direction continuation");
        }
      }
    }
  }
}

inline void inside_three_levels() {
  using W = FlexWritingMode;
  FlexElement root(FlexStyle{.direction=FlexFlow::column, .writing_mode=W::vertical_rl});
  root.set_box_style(Style{}.with_preferred_size({73, 50}));
  auto middle = std::make_unique<FlexElement>(FlexStyle{.direction=FlexFlow::column,
                                                        .writing_mode=W::vertical_lr});
  middle->set_box_style(Style{}.with_preferred_size({73, 50}));
  auto inner = std::make_unique<FlexElement>(FlexStyle{.direction=FlexFlow::column,
                                                       .row_gap=5, .writing_mode=W::vertical_rl});
  inner->set_box_style(Style{}.with_preferred_size({55, 50}));
  inner->append_child(swatch({15, 50}, 1));
  inner->append_child(swatch({35, 50}, 2));
  inner->children()[0]->set_grid_placement(GridPlacement{.breaks={.after=GridBreak::page}});
  middle->append_child(swatch({7, 50}, 3));
  middle->append_child(std::move(inner));
  middle->append_child(swatch({11, 50}, 4));
  root.append_child(std::move(middle));
  (void)root.layout({});
  // Physical left to right: [7][35] gap [15][11]; page starts on the right.
  const auto points = root.fragment_breaks().value().points;
  if (points.size() != 3 || points.front().offset != 11 || points.back().offset != 66 ||
      points[1].offset != 26 || points[1].gutter != 5 || points[1].rule != FlexBreak::force)
    throw std::runtime_error("nested breaks were not translated between each adjacent pair of axes");
}

} // namespace flex_fragment_checks
