#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/element_style_nodes.hpp"
#include "cgpui/ui/flex_scroll.hpp"

#include <stdexcept>

namespace scroll_cases {

inline void relative_overflow() {
  using namespace cgpui;
  for (bool reverse : {false, true}) {
    FlexElement host(FlexStyle{.direction=reverse ? FlexFlow::row_reverse : FlexFlow::row});
    host.set_box_style(Style{.preferred_size={60, 60}, .padding={10, 10, 10, 10}});
    auto item = std::make_unique<StyledElement>(Style{.preferred_size={60, 60}});
    auto* child = item.get();
    host.append_child(std::move(item));
    for (float amount : {10.f, 17.f}) {
      child->set_inset({.top=amount, .left=reverse ? -amount : amount});
      (void)host.layout({});
      const auto m = flex_scroll_metrics(host).value();
      const float delta = amount - 10;
      if (m.scroll.width != 80 + delta || m.scroll.height != 80 + delta ||
          m.min_offset.x != (reverse ? -delta : 0) || m.max_offset.x != (reverse ? 0 : delta) ||
          m.max_offset.y != delta)
        throw std::runtime_error("relative overflow must not translate end padding");
    }
  }
}

} // namespace scroll_cases
