#pragma once

#include "cgpui/ui/element_builder_core.hpp"

#include <stdexcept>

namespace flex_block_margin_cases {
using namespace cgpui;
using W = GridWritingMode;

// Only siblings inside the block share margins. The enclosing flex item
// establishes a formatting context and must contain the first/last margins.
inline void sibling(W mode, float after, float before, float gap, bool separator = false,
                    bool independent = false) {
  const bool vertical = mode != W::horizontal_tb;
  const bool rl = mode == W::sideways_rl || mode == W::vertical_rl;
  auto block = std::make_unique<StyledElement>(Style{.preferred_size=vertical ? Size{0,40} : Size{40,0}});
  block->set_grid_placement({.writing_mode=mode});
  auto& siblings = block->children();
  const auto add = [&](float length, float start, float end) {
    Style style;
    style.preferred_size = vertical ? Size{length,40} : Size{40,length};
    style.margin = !vertical ? EdgeSizes{start,0,end,0} :
                   rl ? EdgeSizes{0,start,0,end} : EdgeSizes{0,end,0,start};
    if (!length && independent) style.overflow = Overflow::hidden;
    siblings.push_back(std::make_unique<StyledElement>(style));
    siblings.back()->set_grid_placement({.writing_mode=mode});
  };
  add(10, 3, after);
  if (separator) add(0, -11, 12);
  add(20, before, 2);
  FlexElement root(FlexStyle{.writing_mode=vertical ? FlexWritingMode::vertical_lr :
                                                    FlexWritingMode::horizontal_tb});
  root.append_child(std::move(block));
  const auto size = root.layout({}).size;
  const auto first = siblings.front()->layout_bounds().value();
  const auto second = siblings.back()->layout_bounds().value();
  const float extent = vertical ? size.width : size.height;
  const float a = vertical ? first.origin.x : first.origin.y;
  const float b = vertical ? second.origin.x : second.origin.y;
  if (extent != 35 + gap || a != (rl ? extent-13 : 3) || b != (rl ? 2 : 13+gap))
    throw std::runtime_error("block siblings lost their signed logical margin in a flex item");
}

inline void run() {
  for (auto mode : {W::horizontal_tb, W::vertical_lr, W::vertical_rl, W::sideways_lr, W::sideways_rl}) {
    sibling(mode, 8, 5, 8);
    sibling(mode, -18, -5, -18);
    sibling(mode, -8, 5, -3);
    sibling(mode, 8, -5, 3);
    sibling(mode, 8, 5, 1, true); // max(8,12,5) - 11
    sibling(mode, 8, 5, 9, true, true); // (8 - 11) + max(12,5)
  }
}
} // namespace flex_block_margin_cases
