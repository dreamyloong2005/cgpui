#pragma once

#include "cgpui/ui/element_builder_core.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/element_style_nodes.hpp"

#include <stdexcept>
#include <string>
#include <vector>

namespace intrinsic_matrix {
using namespace cgpui;

// A single non-replaced box. Three adjacent floats have the same inline
// min/max contributions as "X X" in 10px Ahem. The column needs only "X".
inline void check(GridItemSizing kind, int cell, bool row, float basis, float preferred, float used) {
  FlexElement root(FlexStyle{.direction=row ? FlexFlow::row : FlexFlow::column});
  GridPlacement sizing;
  sizing.limits.width_keyword = sizing.limits.height_keyword = kind;
  root.set_grid_placement(sizing);
  Style style;
  style.margin = {5, 5, 5, 5};
  style.padding = {3, 3, 3, 3};
  style.border_width = {2, 2, 2, 2};
  std::vector<AnyElement> atoms;
  for (int i = 0; i < (row ? 3 : 1); ++i)
    atoms.push_back(div().size(10, 10).flex_item({.float_left=row}).build());
  auto item = std::make_unique<StyledElement>(style, std::move(atoms));
  item->set_flex_item({.grow=0, .shrink=1, .basis={FlexBasisKind::length, basis}});
  root.append_child(std::move(item));
  auto& child = *root.children().front();
  GridPlacement p;
  if (preferred > 0) (row ? p.limits.width : p.limits.height) = GridItemLimit{preferred};
  const auto verify = [&](float content) {
    child.set_grid_placement(p);
    const auto outer = root.layout({}).size;
    const auto box = child.layout_bounds().value();
    if ((row ? outer.width : outer.height) != content + 20 ||
        (row ? box.size.width : box.size.height) != content + 10 ||
        (row ? box.origin.x : box.origin.y) != 5)
      throw std::runtime_error(std::string(kind == GridItemSizing::min_content ? "min" : "max") +
          "-content main-axis box or margin in cell " + std::to_string(cell));
  };
  verify(used);
  const auto original = p;
  (row ? p.limits.min_width : p.limits.min_height) = GridItemLimit{0};
  verify(basis == 2 ? 2.f : 10.f); // §4.5: no content floor. §9.9.3 still applies.
  if (basis == 20) {
    p = original;
    p.limits.max_height = GridItemLimit{4};
    verify(4); // A preferred height alone is not a maximum.
  }
  p = original;
  verify(used);
}

inline void run() {
  for (auto k : {GridItemSizing::min_content, GridItemSizing::max_content}) {
    check(k, 13, true, 2, 0, 10);
    check(k, 14, true, 2, 4, 4);
    check(k, 15, true, 2, k == GridItemSizing::min_content ? 15.f : 40.f, 10);
    check(k, 35, false, 20, 4, 10);
    check(k, 37, false, 2, 0, 10);
    check(k, 38, false, 2, 4, 4);
    check(k, 39, false, 2, 15, 10);
  }
}
} // namespace intrinsic_matrix
