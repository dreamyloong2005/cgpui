#pragma once

#include "cgpui/ui/flex_fragment_flow.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"

#include <stdexcept>

namespace flex_fragment_checks {

inline void parallel_axes() {
  using namespace cgpui;
  using W = FlexWritingMode;
  for (auto mode : {W::vertical_rl, W::vertical_lr, W::sideways_rl, W::sideways_lr}) {
    for (bool reverse : {false, true}) {
      FlexElement root(FlexStyle{.direction=reverse ? FlexFlow::column_reverse : FlexFlow::column,
                                 .wrap=FlexWrap::wrap_reverse, .row_gap=6, .writing_mode=mode});
      root.set_box_style(Style{}.with_preferred_size({66, 100}));
      for (int i = 0; i < 5; ++i) {
        auto item = std::make_unique<FixedSizeElement>(Size{i % 2 ? 20.f : 40.f, 50});
        if (!i) item->set_grid_placement(GridPlacement{.breaks={.after=GridBreak::force}});
        if (i == 4) item->set_position(Position::absolute);
        root.append_child(std::move(item));
      }
      (void)root.layout({});
      root.offset_layout({9, 7});
      const auto flow = flex_fragment_flow(root, 66, 66).value();
      if (flow.runs.size() != 2 || flow.runs[1].children != std::vector<std::size_t>{2, 3} ||
          flow.runs[1].fragments.size() != 1)
        throw std::runtime_error("out-of-flow item or adjacent column contributed a break");
      const auto& parts = flow.runs[0].fragments;
      const bool right = mode == W::vertical_rl || mode == W::sideways_rl;
      const float size = reverse ? 20.f : 40.f;
      if (parts.size() != 2 || !parts[0].forced_after || parts[0].clip.size.width != size ||
          parts[0].clip.origin.x != (right ? 75-size : 9) ||
          parts[1].block_offset != size+6 || parts[1].clip.origin.x != (right ? 9 : 15+size))
        throw std::runtime_error("incorrect physical clip along reversed writing axis");
    }
  }
  FlexElement tall(FlexStyle{.direction=FlexFlow::column, .wrap=FlexWrap::wrap});
  tall.set_box_style(Style{}.with_preferred_size({100, 60}));
  for (float h : {150.f, 30.f, 30.f}) {
    auto item = std::make_unique<FixedSizeElement>(Size{50, h});
    item->set_flex_item(FlexItem{.shrink=0, .basis={FlexBasisKind::length, h}});
    tall.append_child(std::move(item));
  }
  (void)tall.layout({});
  auto result = flex_fragment_flow(tall, 60, 60).value();
  if (result.page_count != 3 || result.runs.size() != 2 || result.runs[1].fragments.size() != 1 ||
      result.runs[0].fragments.size() != 3 || result.runs[0].fragments.back().clip.size.height != 30)
    throw std::runtime_error("oversized item extended unrelated parallel flow");
  auto removed = tall.remove_child(0);
  if (tall.fragment_breaks()) throw std::runtime_error("removed parallel item retained by stale layout");
  (void)tall.layout({});
  if (flex_fragment_flow(tall, 60, 60)->page_count != 1)
    throw std::runtime_error("old continuation survived relayout after removal");
}

} // namespace flex_fragment_checks
