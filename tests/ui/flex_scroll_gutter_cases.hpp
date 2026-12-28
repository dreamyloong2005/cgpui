#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/element_style_nodes.hpp"
#include "cgpui/ui/flex_scroll.hpp"

#include <stdexcept>

namespace scroll_cases {

inline void gutters() {
  using namespace cgpui;
  FlexElement root(FlexStyle{});
  root.set_flex_item({.scrollbar_gutters={12, 16}});
  root.set_box_style(Style{.preferred_size={50, 10}});
  auto item = std::make_unique<StyledElement>(Style{.percentage_size={.width=100.f}});
  root.append_child(std::move(item));
  const auto size = root.layout({}).size;
  const auto client = flex_scroll_metrics(root).value().client;
  if (!(size.width == 50 && size.height == 10 && client.width == 38 && !client.height &&
        root.children()[0]->layout_bounds()->size.width == 38))
    throw std::runtime_error("classic bars clamp inside the padding box");
}

inline void automatic_height() {
  using namespace cgpui;
  for (bool constrained : {false, true}) {
    FlexElement host(FlexStyle{.direction=FlexFlow::column, .wrap=FlexWrap::wrap});
    host.set_flex_item({.scrollbar_gutters={12, 14}});
    Style style{.preferred_size={160, 0}, .padding={5, 5, 5, 5}};
    LayoutInput input;
    if (constrained) input.constraints.max_size.height = 90;
    else style.max_size.height = 80;
    host.set_box_style(style);
    for (int i = 0; i < 2; ++i)
      host.append_child(std::make_unique<StyledElement>(Style{.preferred_size={40, 40}}));
    const auto size = host.layout(input).size;
    const auto metrics = flex_scroll_metrics(host).value();
    if (size.height != 64 || metrics.client.height != 50 || metrics.scroll.height != 50 ||
        host.children()[1]->layout_bounds()->origin.y != 5)
      throw std::runtime_error("auto-sized column must reserve the classic scrollbar before wrapping");
  }
}

} // namespace scroll_cases
