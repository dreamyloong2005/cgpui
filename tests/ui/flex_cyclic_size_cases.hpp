#pragma once

#include "cgpui/ui/element_builder_core.hpp"

#include <stdexcept>

namespace cyclic_size_cases {
using namespace cgpui;

inline void check(bool column, bool vertical, GridItemSizing keyword, int property) {
  const bool width = column == vertical;
  FlexStyle css{.direction=column ? FlexFlow::column : FlexFlow::row, .inline_flex=true,
                .writing_mode=vertical ? FlexWritingMode::vertical_lr : FlexWritingMode::horizontal_tb};
  FlexElement root(css);
  GridPlacement container;
  (width ? container.limits.width_keyword : container.limits.height_keyword) = keyword;
  root.set_grid_placement(container);
  root.append_child(div().size(80, 80).flex_shrink(0).build());
  auto child = div().child(div().size(20, 20)).build();
  FlexItem props{.shrink=0};
  GridPlacement p;
  const GridItemLimit half{0, 50};
  auto& l = p.limits;
  if (property == 0) props.basis = {FlexBasisKind::length, 0, 50, true};
  if (property == 1) (width ? l.width : l.height) = half;
  if (property == 2) (width ? l.min_width : l.min_height) = half;
  child->set_flex_item(props);
  child->set_grid_placement(p);
  root.append_child(std::move(child));
  const auto size = root.layout({}).size;
  const auto box = root.children().back()->layout_bounds()->size;
  // The percentage is cyclic during intrinsic measurement, not during
  // final inline layout. An intrinsically sized block axis stays indefinite.
  if ((width ? size.width : size.height) != 100 || (width ? box.width : box.height) != (column ? 20 : 50))
    throw std::runtime_error("intrinsic inline percentages must resolve once without resizing the container");
}

inline void run() {
  for (auto k : {GridItemSizing::automatic, GridItemSizing::min_content, GridItemSizing::max_content})
    for (bool vertical : {false, true})
      for (bool column : {false, true})
        for (int property = 0; property < 3; ++property) check(column, vertical, k, property);
}
} // namespace cyclic_size_cases
