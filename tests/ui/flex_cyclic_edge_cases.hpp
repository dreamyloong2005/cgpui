#pragma once

#include "cgpui/ui/element_builder_core.hpp"

#include <stdexcept>

namespace cyclic_edge_cases {
using namespace cgpui;

inline void check(bool vertical, bool nested) {
  FlexStyle css{.inline_flex=true, .writing_mode=vertical ? FlexWritingMode::vertical_rl
                                                        : FlexWritingMode::horizontal_tb};
  FlexElement root(css);
  auto child = nested ? div().css_flex(css).border_1().build() : div().border_1().build();
  const GridEdgeLength full{0, 100};
  child->set_grid_placement({.padding={full, full, full, full}});
  root.append_child(std::move(child));
  const auto size = root.layout({}).size;
  const auto box = root.children().front()->layout_bounds()->size;
  if ((vertical ? size.height : size.width) != 2 || (vertical ? size.width : size.height) != 6 ||
      box.width != 6 || box.height != 6)
    throw std::runtime_error("cyclic edge percentages must resolve after intrinsic sizing");
}

inline void cyclic_edges(bool vertical) {
  for (bool nested : {false, true}) check(vertical, nested);
}
} // namespace cyclic_edge_cases
