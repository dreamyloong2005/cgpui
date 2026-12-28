#pragma once

#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

namespace descendant_break {
using namespace cgpui;
constexpr auto green = rgb(0, 128, 0), teal = rgb(0, 128, 128), orange = rgb(255, 165, 0);

inline int pigment(Color c) {
  if (c.a == 1) {
    if (!c.r && c.g == green.g && !c.b) return 1;
    if (!c.r && c.g == teal.g && c.b == teal.b) return 2;
    if (c.r == orange.r && c.g == orange.g && !c.b) return 3;
  }
  throw std::runtime_error("unexpected positioned descendant background");
}

inline auto positioned(const char* lines, Color color) {
  auto placement = parse_grid_placement(std::string(lines) + ";inset:0").value();
  return div().absolute().grid_placement(placement).bg(color);
}

inline AnyElement panel(int id) {
  auto item = div().bg(green)
      .child(positioned(id == 14 ? "grid-row:2 / 3" : "grid-row-start:2", id == 13 ? teal : green))
      .child(positioned("grid-row-start:3", id == 13 ? orange : green));
  // Match the CSS blocks' automatic inline width, including the empty
  // in-flow child following both positioned descendants in 014.
  if (id == 14) item = std::move(item).child(div().w_pct(100));
  // 012 uses three equal columns of a 100px host. Multiply all lengths,
  // including the page height, by three for exact one-third-pixel units.
  const auto rows = id == 12 ? "300px 300px 300px" : id == 13 ? "40px 100px 40px;row-gap:10px" :
                    id == 7 ? "50px auto 50px" : "50px 100px 50px";
  auto root = grid().relative().w(id == 12 ? 100 : 50)
      .grid_template(parse_grid_template(std::string("grid-template-rows:") + rows).value())
      .child(std::move(item));
  if (id != 7) return std::move(root).build();
  const auto block = [](float h) { return div().w_pct(100).h(h).grid_breaks({.inside=GridBreak::avoid}); };
  return std::move(root).child(div().child(block(20)).child(block(50))).build();
}

inline const StyledElement& owner(const GridElement& grid, const GridItemSlice& s) {
  const auto* item = grid.children().at(s.child_index).get();
  for (auto k : s.descendants) item = dynamic_cast<const StyledElement&>(*item).children().at(k).get();
  return dynamic_cast<const StyledElement&>(*item);
}
} // namespace descendant_break
