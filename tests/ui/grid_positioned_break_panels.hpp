#pragma once

#include "grid_test_support.hpp"

namespace positioned_break {
using namespace cgpui;
constexpr auto green = rgb(0, 128, 0), red = rgb(255, 0, 0), white = rgb(255, 255, 255);

inline auto positioned(float w, float h, const char* css = "", std::optional<Size> cb = {}) {
  auto placement = parse_grid_placement(css).value();
  if (cb) placement.external_containing_block = Rect{{}, *cb};
  return div().absolute().grid_placement(placement).size(w, h).bg(green);
}

inline AnyElement local(int id) {
  if (id == 1) { // Positioned wrapper inside the fragmented flow.
    return div().css_grid().size(50, 200)
        .child(positioned(50, 200, "", Size{50, 200})).build();
  }
  const auto spec = parse_grid_template(id == 5 ? "grid-template-rows:50px auto" :
                                        id == 4 ? "grid-template-rows:50px 100px" :
                                                  "grid-template-rows:50px 150px").value();
  auto root = grid().relative().grid_template(spec).w(50);
  if (id != 5) root = std::move(root).h(200);
  if (id == 2)
    return std::move(root).child(positioned(50, 150, "grid-row:1/3;align-self:end"))
        .child(positioned(50, 50, "grid-row-start:1;align-self:start")).build();
  if (id == 3)
    return std::move(root).child(positioned(50, 150, "grid-row:1/3;align-self:center"))
        .child(positioned(50, 25, "grid-row:1/3;align-self:end"))
        .child(positioned(50, 25, "grid-row:1/3;align-self:start")).build();
  root = std::move(root).child(positioned(50, 100));
  if (id == 4)
    return std::move(root).child(div().row_start(2).grid_breaks({.before=GridBreak::column}).h(50).bg(green))
        .child(positioned(50, 50, "grid-row-start:2;align-self:end")).build();
  // Plain CSS blocks fill their parent's available inline width.
  const auto block = [] { return div().w_pct(100).h(40).grid_breaks({.inside=GridBreak::avoid}); };
  return std::move(root).child(div().row_start(2).child(block()).child(block()))
      .child(positioned(50, 40, "grid-row-start:2;align-self:end"))
      .child(positioned(50, 60, "bottom:-60px")).build();
}

// Here the multicolumn box itself establishes the containing block.
// Its positioned child is not cut at the Grid's column boundaries.
inline AnyElement external(int id) {
  const Size host{100, 100};
  if (id == 8)
    return div().css_grid().size(50, 200).child(positioned(100, 100, "", host))
        .child(div().size(50, 200).bg(red)).build();
  if (id == 11)
    return grid().size(50, 200).grid_template(parse_grid_template("grid-template-rows:100px 100px").value())
        .child(div().row_start(1).size(50, 100).bg(red)).child(div().row_start(2).size(50, 100).bg(green))
        .child(positioned(50, 100, "grid-row:1/3", host)).build();
  auto root = grid().size(25, 400).grid_template(
      parse_grid_template(id == 9 ? "align-items:end" : "align-items:center").value());
  const auto solid = [] { return div().size(25, 100).bg(green); };
  auto overlay = positioned(25, 100, "", host);
  if (id == 9)
    return std::move(root).child(std::move(overlay)).child(solid()).child(solid()).child(solid())
        .child(div().size(25, 100).bg(red)).build();
  const auto halves = [](ElementBuilder box, Color color) {
    return std::move(box).child(div().size(25, 50)).child(div().size(25, 50).bg(color));
  };
  return std::move(root).child(halves(std::move(overlay), white)).child(solid())
      .child(halves(solid(), red)).child(solid()).child(solid()).build();
}
} // namespace positioned_break
