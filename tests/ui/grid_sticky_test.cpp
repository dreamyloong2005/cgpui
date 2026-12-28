#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using grid_test::expect;

GridPlacement at(std::string_view css, Rect port) {
  auto result = parse_grid_placement(css).value();
  result.sticky = GridStickyPosition{port};
  return result;
}

void aligned_then_constrained() {
  // The scroll ancestor starts before the grid. Inset percentages use its
  // scrollport dimensions, not the area, item or grid dimensions.
  const Rect port{{-10, -20}, {120, 160}};
  auto box = grid().size(180, 140).grid_rows(1).grid_cols(1)
      .child(div().grid_placement(at("grid-area:1/1;place-self:start;left:50%;top:50%", port)).size(20, 10))
      .child(div().grid_placement(at("grid-area:1/1;place-self:center;left:50%;top:50%", port)).size(20, 10))
      .child(div().grid_placement(at("grid-area:1/1;place-self:end;right:10px;bottom:30px", port)).size(20, 10))
      .build();
  (void)box->layout({});
  expect(box, 0, {{50, 60}, {20, 10}});
  expect(box, 1, {{80, 65}, {20, 10}});
  expect(box, 2, {{80, 100}, {20, 10}});
  auto& child = *grid_test::grid_node(box).children()[0];
  auto item = child.grid_placement();
  item.sticky->scrollport.origin = {180, 140};
  child.set_grid_placement(item);
  (void)box->layout({});
  expect(box, 0, {{160, 130}, {20, 10}});
  item.sticky->containing_block = Rect{{50, 50}, {60, 60}};
  child.set_grid_placement(item);
  (void)box->layout({});
  expect(box, 0, {{90, 100}, {20, 10}});
}

void logical_end_and_auto() {
  // Both insets set: reduce only logical end if the item won't fit.
  const Rect port{{40, 20}, {20, 20}};
  for (bool rtl : {false, true}) {
    auto tracks = parse_grid_template("grid:100px/100px").value();
    tracks.rtl = rtl;
    auto box = grid().size(100, 100).grid_template(tracks)
        .child(div().grid_placement(at("grid-area:1/1;left:5px;right:5px;top:0", port)).size(30, 30))
        .child(div().grid_placement(at("grid-area:1/1;place-self:end;top:0", port)).size(30, 30))
        .build();
    (void)box->layout({});
    expect(box, 0, {{rtl ? 25.f : 45.f, 20}, {30, 30}});
    expect(box, 1, {{rtl ? 0.f : 70.f, 70}, {30, 30}});
  }
}

void position_box() {
  const Rect port{{10, 10}, {200, 200}};
  auto box = grid().size(100, 100).grid_rows(1).grid_cols(1)
      .child(div().grid_placement(at("grid-area:1/1;place-self:start;top:5px;left:10px", port))
          .m(4).size(20, 20)).build();
  (void)box->layout({});
  expect(box, 0, {{16, 11}, {28, 28}});
}
} // namespace

int main() {
  try {
    aligned_then_constrained();
    logical_end_and_auto();
    position_box();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
