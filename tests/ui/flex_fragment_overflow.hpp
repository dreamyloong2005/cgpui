#pragma once

#include "cgpui/ui/flex_fragment.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"

#include <array>
#include <stdexcept>

namespace flex_fragment_checks {

inline void overflow(bool vertical) {
  using namespace cgpui;
  FlexStyle css{.direction=FlexFlow::column};
  if (vertical) css.writing_mode = FlexWritingMode::vertical_rl;
  FlexElement root(css);
  Style style;
  style.preferred_size = vertical ? Size{100, 200} : Size{200, 100};
  for (int i = 0; i < 2; ++i) {
    auto item = std::make_unique<FixedSizeElement>(vertical ? Size{75, 200} : Size{200, 75});
    item->set_flex_item(FlexItem{.shrink=0, .basis={FlexBasisKind::length, 75}});
    root.append_child(std::move(item));
  }
  root.set_box_style(style);
  (void)root.layout({});
  root.offset_layout({10, 27});
  const std::array edges{FlexBreakpoint{75}};
  const auto partial = flex_fragments(root, 100, 74, edges).value();
  if (partial.size() != 3 || partial.front().remaining != 150 || partial[1].block_offset != 0 ||
      partial[2].block_offset != 75 || partial.front().forced_after)
    throw std::runtime_error("no item fits: first fragment must move to next page");
  if (flex_fragments(root, 100, 75, edges)->size() != 2)
    throw std::runtime_error("first item fits exactly: keep it in remaining space");
  const auto forced = flex_fragments(root, 100, 74, std::array{FlexBreakpoint{60, 0, FlexBreak::force}}).value();
  if (forced.size() != 2 || !forced.front().forced_after || forced[1].block_offset != 60)
    throw std::runtime_error("forced break inside item must take precedence");
  const auto split = flex_fragments(root, 100, 100, std::array{FlexBreakpoint{75}}).value();
  if (split.size() != 2 || split[0].remaining != 75)
    throw std::runtime_error("visible overflowing items truncated at container edge");
  const auto& last = split.back().clip;
  if (vertical ? last.origin.x != -40 || last.size.width != 75 :
                 last.origin.y != 102 || last.size.height != 75)
    throw std::runtime_error("continuation escaped logical block coordinates");
  style.overflow = Overflow::hidden;
  root.set_box_style(style);
  (void)root.layout({});
  if (flex_fragments(root, 100, 100)->size() != 1)
    throw std::runtime_error("clipped overflow expanded the page");
}

} // namespace flex_fragment_checks
