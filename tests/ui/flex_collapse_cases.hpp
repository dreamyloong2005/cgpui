#pragma once

#include "cgpui/ui/element_builder_core.hpp"

#include <stdexcept>
#include <string>

namespace flex_collapse_cases {
using namespace cgpui;

inline void stretched_strut() {
  auto tree = div().css_flex({.wrap=FlexWrap::wrap}).size(25, 60)
      .child(div().size(25, 10)).child(div().w(10).flex_item({.collapsed=true}))
      .child(div().size(10, 30)).build();
  (void)tree->layout({});
  auto rect = dynamic_cast<FlexElement&>(*tree).children().back()->layout_bounds();
  if (rect->origin.y != 40) throw std::runtime_error("collapse must save the stretched line size");
}

inline void trailing_strut() {
  auto tree = div().css_flex({.wrap=FlexWrap::wrap}).w(100)
      .child(div().size(120, 10).flex_shrink(0))
      .child(div().size(10, 20).flex_item({.collapsed=true})).build();
  auto& row = dynamic_cast<FlexElement&>(*tree);
  for (float width : {100.f, 120.f, 100.f}) {
    row.set_box_style(Style{}.with_preferred_size({width, 0}));
    // A zero-sized strut joins an exact fit but not an oversized item.
    const float height = row.layout({}).size.height;
    if (height != (width == 100 ? 30 : 20))
      throw std::runtime_error("trailing collapsed line height: " + std::to_string(height));
  }
}

inline void next_line(bool column) {
  FlexStyle css{.direction=column ? FlexFlow::column : FlexFlow::row, .wrap=FlexWrap::wrap};
  css.row_gap = css.column_gap = 3;
  auto tree = (column ? div().css_flex(css).h(100) : div().css_flex(css).w(100))
      .child(div().size(column ? 10 : 120, column ? 120 : 10).flex_shrink(0))
      .child(div().size(column ? 20 : 10, column ? 10 : 20).flex_item({.collapsed=true}))
      .child(div().size(column ? 10 : 50, column ? 50 : 10)).build();
  const auto size = tree->layout({}).size;
  const auto rect = dynamic_cast<FlexElement&>(*tree).children().back()->layout_bounds().value();
  if ((column ? size.width : size.height) != 33 || (column ? rect.origin.x : rect.origin.y) != 13)
    throw std::runtime_error("strut must size the following line after an oversized item");
}

inline void run() {
  stretched_strut();
  trailing_strut();
  next_line(false);
  next_line(true);
}

} // namespace flex_collapse_cases
