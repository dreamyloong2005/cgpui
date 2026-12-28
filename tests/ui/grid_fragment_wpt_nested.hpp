#pragma once

#include "grid_test_support.hpp"

namespace grid_break_panels {
using namespace cgpui;
using B = GridBreak;

inline auto green() { return div().bg(rgb(0,128,0)); }

// Native transcriptions of css/css-break/grid/grid-item-fragmentation.
// The outer columns, red canvas and absolute overlays belong to the host.
inline auto blocks(float tail) {
  return green().child(div().h(30)).child(div().h(tail).grid_breaks({.before=B::column}));
}

inline AnyElement nested(int id) {
  if (id == 40)
    return grid().w(50).grid_template(parse_grid_template(
        "grid-template-areas:'a b' 'c c';grid-template-columns:25px 25px").value())
        .child(blocks(50).grid_area("b")).child(green().grid_area("a"))
        .child(green().grid_area("c").h(20)).build();
  if (id == 42)
    return grid().w(25).grid_template(parse_grid_template("grid-template-columns:25px").value())
        .child(blocks(50)).child(blocks(10)).child(green().h(190)).build();
  auto root = grid().w(id == 48 ? 25.F : 50.F).grid_template(parse_grid_template(id == 48
      ? "grid-template-rows:50px 50px 200px" : "grid-template-rows:50px 100px").value());
  if (id == 44)
    return std::move(root).child(green()).child(green().grid_breaks({.before=B::avoid})
        .child(div().grid_breaks({.before=B::column}))).build();
  if (id == 45)
    return std::move(root).child(green().grid_breaks({.after=B::avoid})
        .child(div().child(div().grid_breaks({.after=B::column})))).child(green()).build();
  auto inner = grid().bg(rgb(0,128,0)).grid_template(parse_grid_template("grid-template-columns:auto auto").value());
  if (id == 46)
    return std::move(root).child(green()).child(std::move(inner).grid_breaks({.before=B::avoid})
        .child(div()).child(div().grid_breaks({.before=B::column}))).build();
  if (id == 47)
    return std::move(root).child(std::move(inner).grid_breaks({.after=B::avoid})
        .child(div().grid_breaks({.after=B::column})).child(div())).child(green()).build();
  return std::move(root).child(green()).child(std::move(inner).grid_breaks({.before=B::avoid, .after=B::avoid})
      .child(div().grid_breaks({.before=B::column, .after=B::column})).child(div())).child(green()).build();
}

} // namespace grid_break_panels
