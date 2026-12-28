#include "grid_test_support.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"
#include "cgpui/ui/grid_subgrid_scroll.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using grid_test::expect;
using W = GridWritingMode;

void placement(bool rl, bool rtl) {
  auto spec = parse_grid_template("grid:20px 40px / 30px 70px").value();
  spec.writing_mode = rl ? W::sideways_rl : W::sideways_lr;
  spec.text_orientation = GridTextOrientation::upright;
  spec.rtl = rtl;
  const auto p = parse_grid_placement("grid-area:1/1/2/2").value();
  auto root = grid().grid_template(spec).size(60, 100)
      .child(div().grid_placement(p)).child(div().grid_placement(p).absolute().inset({})).build();
  const auto state = grid_test::grid_node(root).layout_grid({});
  const bool bottom = rl == rtl;
  const Rect box{{rl ? 40.F : 0.F, bottom ? 70.F : 0.F}, {20, 30}};
  expect(root, 0, box);
  expect(root, 1, box);
  const auto rows = state.fragments(40).value();
  const auto columns = state.fragments(70, 70, GridFragmentainer::page, true).value();
  if (state.rtl != rtl || rows.at(0).clip.origin.x != box.origin.x ||
      columns.at(0).clip.origin.y != box.origin.y || columns.at(0).clip.size.height != 30)
    throw std::runtime_error("inline progression and direction conflated when fragmenting sideways");
  const GridLaneItem items[]{{p, 30, 30, -1, 20}};
  const auto lanes = layout_grid_lanes(spec, items, {.available=100, .stacking_extent=60}).value();
  const auto lane = grid_lane_margin_box(spec, lanes, 0, p, box.size).value();
  if (lane.origin.x != box.origin.x || lane.origin.y != box.origin.y)
    throw std::runtime_error("sideways lane position");
  const auto bar = reserve_subgrid_scrollbars(spec, {}, {.gutters={11,13}}, true).value();
  if ((bottom ? bar.reserved.top : bar.reserved.bottom) != 13)
    throw std::runtime_error("stable gutter not on inline-end");
}

void alignment(bool rtl) {
  auto spec = parse_grid_template("grid:40px / 60px;justify-content:left").value();
  spec.writing_mode = W::sideways_lr;
  spec.rtl = rtl;
  auto root = grid().grid_template(spec).size(40,100)
      .child(div().size(10,15).grid_placement(parse_grid_placement("grid-area:1/1;justify-self:left").value()))
      .child(div().size(10,15).grid_placement(parse_grid_placement("grid-area:1/1;justify-self:right").value()))
      .child(div().size(10,15).grid_placement(parse_grid_placement(
          "grid-area:1/1;writing-mode:vertical-rl;direction:ltr;place-self:self-start").value())).build();
  (void)root->layout({});
  // line-left is bottom for both directions; the last subject starts at the top right.
  expect(root, 0, {{0,85},{10,15}});
  expect(root, 1, {{0,40},{10,15}});
  expect(root, 2, {{30,40},{10,15}});
}

void shared_tracks() {
  auto root = grid().grid_template(parse_grid_template("grid:30px 70px / 60px").value())
      .child(grid().grid_template(parse_grid_template("writing-mode:sideways-lr;grid:60px / subgrid").value())
          .row_span_full().child(div().col_start(1)).child(div().col_start(2))).build();
  (void)root->layout({});
  const auto& child = grid_test::grid_node(root).children()[0];
  expect(child, 0, {{0,30},{60,70}});
  expect(child, 1, {{0,0},{60,30}});
}

void baseline(bool rl) {
  auto spec = parse_grid_template("grid:60px / 40px 40px;align-items:baseline").value();
  spec.writing_mode = rl ? W::sideways_rl : W::sideways_lr;
  auto root = grid().grid_template(spec).size(60,80)
      .child(div().size(20,40)).child(div().size(35,40)).build();
  const auto& node = grid_test::grid_node(root);
  (void)root->layout({});
  // Alphabetic baseline at line-under (right in sideways-lr, left in sideways-rl).
  expect(root, 0, {{rl ? 25.F : 15.F, rl ? 0.F : 40.F},{20,40}});
  if (node.block_baseline() != (rl ? 25.F : 35.F)) throw std::runtime_error("sideways baseline export");
}
} // namespace

int main() {
  try {
    for (bool rl : {false, true}) {
      for (bool rtl : {false, true}) placement(rl, rtl);
      alignment(rl);
      baseline(rl);
    }
    shared_tracks();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
