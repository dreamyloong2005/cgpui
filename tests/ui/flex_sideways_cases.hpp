#pragma once

#include "cgpui/ui/element_builder_core.hpp"
#include "cgpui/ui/flex_scroll.hpp"

#include <stdexcept>

namespace flex_sideways_cases {
using namespace cgpui;
using Mode = GridWritingMode;

inline void alignment() {
  for (auto mode : {Mode::sideways_lr, Mode::sideways_rl})
    for (bool rtl : {false, true})
      for (bool column : {false, true})
        for (bool absolute : {false, true})
          for (auto align : {FlexAlign::self_start, FlexAlign::self_end}) {
            FlexStyle style{.direction=column ? FlexFlow::column : FlexFlow::row};
            FlexElement root(style);
            root.set_box_style(Style{}.with_preferred_size({50, 80}));
            auto child = div().size(20, 30).flex_item({.align_self=align}).build();
            if (absolute) child->set_position(Position::absolute);
            child->set_grid_placement({.writing_mode=mode, .rtl=rtl});
            root.append_child(std::move(child));
            for (auto wrap : {FlexWrap::nowrap, FlexWrap::wrap_reverse}) {
              style.wrap = wrap;
              root.set_css_style(style);
              (void)root.layout({});
              const auto pos = root.children()[0]->layout_bounds()->origin;
              // In sideways-lr the LTR inline start is *bottom*. RTL
              // flips only the inline axis, never block progression.
              const bool far = column ? mode == Mode::sideways_rl : (mode == Mode::sideways_lr) != rtl;
              const bool end = far != (align == FlexAlign::self_end);
              if ((column ? pos.x : pos.y) != (end ? (column ? 30 : 50) : 0))
                throw std::runtime_error("self alignment lost the sideways item's own start edge");
            }
          }
}

inline void block_and_scroll() {
  for (auto mode : {Mode::sideways_lr, Mode::sideways_rl, Mode::vertical_lr, Mode::vertical_rl})
    for (bool rtl : {false, true}) {
      auto box = div().size(50, 80).child(div().size(70, 110)).build();
      box->set_grid_placement({.writing_mode=mode, .rtl=rtl});
      FlexElement root(FlexStyle{});
      root.set_box_style(Style{}.with_preferred_size({100, 100}));
      root.append_child(std::move(box));
      (void)root.layout({});
      const auto& item = dynamic_cast<const StyledElement&>(*root.children()[0]);
      const auto pos = item.children()[0]->layout_bounds()->origin;
      const bool right = mode == Mode::sideways_rl || mode == Mode::vertical_rl;
      const bool bottom = rtl != (mode == Mode::sideways_lr);
      if (pos.x != (right ? -20 : 0) || pos.y != (bottom ? -30 : 0))
        throw std::runtime_error("incorrect start edge in sideways Flex item");
      const auto m = flex_scroll_metrics(item).value();
      if (m.min_offset.x != pos.x || m.min_offset.y != pos.y ||
          m.scroll.width != 70 || m.scroll.height != 110)
        throw std::runtime_error("sideways overflow must remain reachable on both axes");
    }
}
} // namespace flex_sideways_cases
