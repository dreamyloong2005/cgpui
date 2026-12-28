#pragma once

#include "cgpui/ui/element_builder_core.hpp"
#include "cgpui/ui/flex_css.hpp"

#include <stdexcept>

namespace intrinsic_base_cases {
using namespace cgpui;

inline void check(std::string_view first, std::string_view second, float preferred,
                  float minimum, float actual, float maximum) {
  auto atom = [] { return div().size(100, 10).flex_item({.float_left=true}); };
  auto block = preferred > 0 ? div().w(preferred) : div();
  auto host = div().css_flex()
      .child(std::move(block).flex_item(parse_flex_item(first).value()).child(atom()).child(atom()))
      .child(div().w(200).flex_item(parse_flex_item(second).value())).build();
  auto& root = dynamic_cast<FlexElement&>(*host);
  GridPlacement placement;
  placement.limits.width_keyword = GridItemSizing::min_content;
  root.set_grid_placement(placement);
  if (root.layout({}).size.width != minimum || root.children().front()->layout_bounds()->size.width != actual)
    throw std::runtime_error("intrinsic flex fraction must use the constrained basis, not the final basis");
  placement.limits.width_keyword = GridItemSizing::max_content;
  root.set_grid_placement(placement);
  if (root.layout({}).size.width != maximum)
    throw std::runtime_error("min-content basis leaked into max-content measurement");
}

inline void run() {
  // Two adjacent floats give the first item a 100px minimum but a 200px unwrapped basis.
  constexpr auto sibling = "flex:1 1 100px";
  for (const auto css : {"flex:0 0 auto", "flex:0 1 auto", "flex:0 0 content"})
    check(css, sibling, 0, 300, 200, 400);
  check("flex:0 0 50%", sibling, 0, 300, 150, 400);
  check("flex:0 0 calc(50% - 10px)", sibling, 0, 300, 140, 400);
  check("flex:0 0 150px", sibling, 0, 350, 150, 350);
  check("flex:0 0 auto", sibling, 150, 350, 150, 350);
  // §9.9.1.1: the constrained basis participates in both choosing and applying the fraction.
  check("flex:1 1 content", "flex:1 1 200px", 150, 400, 200, 400);
  check("flex:0 0 auto", "flex:.5 1 100px", 0, 250, 200, 350);
}

} // namespace intrinsic_base_cases
