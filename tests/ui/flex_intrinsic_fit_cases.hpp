#pragma once

#include "cgpui/ui/element_builder_core.hpp"
#include "cgpui/ui/flex_css.hpp"
#include "grid_wpt_ahem.hpp"

#include <stdexcept>

namespace intrinsic_fit_cases {
using namespace cgpui;

inline AnyElement floats() {
  auto atom = [] { return div().size(10, 10).flex_item({.float_left=true}); };
  return div().child(atom()).child(atom()).child(atom()).build();
}

// Each item has a 10px minimum and a 30px unwrapped width. The keyword
// depends on available space; the function supplies its own argument.
inline void check(AnyElement item) {
  FlexElement root(FlexStyle{});
  root.append_child(std::move(item));
  auto& child = *root.children().front();
  const auto verify = [&](GridItemSizing kind, float expected) {
    GridPlacement sizing;
    sizing.limits.width_keyword = kind;
    root.set_grid_placement(sizing);
    if (root.layout({}).size.width != expected || child.layout_bounds()->size.width != expected)
      throw std::runtime_error("fit-content basis lost the intrinsic constraint or function argument");
  };
  child.set_flex_item(parse_flex_item("flex:0 0 fit-content").value());
  verify(GridItemSizing::min_content, 10);
  verify(GridItemSizing::max_content, 30);
  child.set_flex_item(parse_flex_item("flex:0 0 fit-content(25px)").value());
  verify(GridItemSizing::min_content, 25);
  verify(GridItemSizing::max_content, 25);
}

inline void fit_line() {
  auto atom = [] { return div().size(80, 40).flex_item({.float_left=true}); };
  auto tree = div().css_flex({.direction=FlexFlow::column, .wrap=FlexWrap::wrap}).w(80)
      .child(div().flex_item({.align_self=FlexAlign::start}).child(atom()).child(atom()))
      .child(div().w(160)).build();
  (void)tree->layout({});
  const auto& block = *dynamic_cast<FlexElement&>(*tree).children().front();
  const auto& last = dynamic_cast<const StyledElement&>(block).children().back();
  const auto size = block.layout_bounds()->size;
  if (size.width != 160 || size.height != 80 || last->layout_bounds()->origin.x != 80)
    throw std::runtime_error("fit-content must use final line size with frozen main size");
}

inline void run() {
  fit_line();
  check(floats());
  auto nested = std::make_unique<FlexElement>(FlexStyle{});
  nested->append_child(floats());
  check(std::move(nested));
  // Ahem "X X", with a break opportunity after the first word.
  grid_wpt::Box words;
  words.values = {{"line_height", 10}, {"space_width", 10}, {"min_content", 10},
                  {"max_content", 30}, {"word_0", 10}, {"word_1", 10}};
  check(std::make_unique<grid_wpt::AhemBox>(std::move(words), Style{}));
}

} // namespace intrinsic_fit_cases
