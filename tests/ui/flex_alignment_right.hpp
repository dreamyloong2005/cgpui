#pragma once

#include "cgpui/ui/element_builder_core.hpp"
#include "cgpui/ui/flex_css.hpp"

#include <stdexcept>

namespace flex_alignment_checks {

// flexbox-justify-content-horiz-004.xhtml, panels 25-27. Exercise parsing,
// margin-box sizing, placement and translation even below the viewport.
inline void right_overflow() {
  using namespace cgpui;
  FlexElement row(FlexStyle{});
  const auto verify = [&](const char* css, float width, float first) {
    row.set_css_style(parse_flex_style(css).value());
    row.set_box_style(Style{}.with_preferred_size({width, 0}));
    (void)row.layout({});
    row.offset_layout({100, 600});
    constexpr float offsets[] = {0, 50, 100};
    constexpr float widths[] = {45, 44, 49};
    const auto items = row.children();
    for (std::size_t i = 0; i < items.size(); ++i) {
      const auto box = items[i]->layout_bounds().value();
      if (box.origin.x != first + offsets[i] || box.size.width != widths[i])
        throw std::runtime_error(css);
    }
  };
  const auto check = [&](float x) {
    verify("justify-content:right", 30, x);
    verify("justify-content:unsafe right", 30, x);
    verify("justify-content:safe right", 30, 100);
    verify("justify-content:safe right", 180, x + 150);
    verify("justify-content:flex-end", 30, x);
  };
  row.append_child(div().h(10).p(2).border_width({1, 2, 3, 4})
      .flex_item(parse_flex_item("flex:0 0 35px").value()).build());
  check(85);
  row.append_child(div().h(10).padding({4, 3, 2, 1}).margin({2, 3, 4, 5})
      .flex_item(parse_flex_item("flex:0 0 40px").value()).build());
  check(33);
  row.append_child(div().h(10).margin(EdgeSizes::all(3)).border_width(EdgeSizes::all(2))
      .flex_item(parse_flex_item("flex:0 0 45px").value()).build());
  check(-22);
}

} // namespace flex_alignment_checks
