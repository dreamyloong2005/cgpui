#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void rows(std::string gap, std::string child, bool distributed, bool fixed) {
  const auto local = parse_grid_template("grid:subgrid / 50px;align-items:baseline;row-gap:" + gap).value();
  const auto item = parse_grid_placement(child).value();
  auto sub = grid().grid_template(local).row_span_full()
      .child(div().grid_placement(item)).child(div().grid_placement(item));
  auto root = grid().grid_template(parse_grid_template(
      "grid:100px 100px / 50px 50px;align-items:baseline;align-content:space-between").value())
      .h(distributed ? 240 : 200).child(std::move(sub)).child(div().h(20)).child(div().h(20)).build();
  const auto& grid = grid_test::grid_node(root);
  for (int pass = 0; pass < 2; ++pass) {
    (void)grid.layout_grid({});
    // Grid §9: the subgrid gap centers on the parent's gutter. Each
    // synthesized baseline is the bottom edge of the actual child.
    const float h = fixed ? 40 : (distributed ? 54 : 45);
    const float y = distributed ? 132 : 110;
    grid_test::expect(grid.children()[0], 0, {{0, 0}, {50, h}});
    grid_test::expect(grid.children()[0], 1, {{0, y}, {50, h}});
    grid_test::expect(root, 1, {{50, h-20}, {50, 20}});
    grid_test::expect(root, 2, {{50, y+h-20}, {50, 20}});
  }
}

void nested() {
  auto inner = grid().grid_template(parse_grid_template(
      "grid:subgrid / 50px;align-items:baseline;row-gap:20%").value())
      .row_span(2).child(div().h_pct(50)).child(div().h_pct(50));
  auto outer = grid().grid_template(parse_grid_template("grid:subgrid / 50px;row-gap:10%").value())
      .row_span_full().child(std::move(inner));
  auto root = grid().grid_template(parse_grid_template(
      "grid:repeat(3,100px) / 50px 50px;align-items:baseline").value())
      .child(std::move(outer)).child(div().h(20)).child(div().h(20)).build();
  (void)root->layout({});
  // The outer gap is 30, leaving the inner subgrid 185px and a 37px
  // gap. Row breadths 81.5 and 66.5 give baselines 40.75 and 151.75.
  grid_test::expect(root, 1, {{50, 20.75F}, {50, 20}});
  grid_test::expect(root, 2, {{50, 131.75F}, {50, 20}});
}

void intrinsic_limit(std::string gap, bool minimum) {
  auto sub = grid().grid_template(parse_grid_template(
      "grid:subgrid / 50px;align-items:baseline;row-gap:" + gap).value())
      .row_span_full().child(div().grid_placement(parse_grid_placement(
          minimum ? "height:48px;min-height:50%" : "height:48px;max-height:50%").value()));
  auto root = grid().grid_template(parse_grid_template(
      "grid:auto 100px / 50px 50px;align-items:baseline").value())
      .h(200).child(std::move(sub)).child(div().h(20)).build();
  (void)root->layout({});
  // The unshimmed auto row gives the local item 90px, not 100px.
  // A 45px minimum leaves the 48px child independent. A 45px maximum
  // clamps the same child, so it cannot join the group (§11.4).
  const auto& grid = grid_test::grid_node(root);
  grid_test::expect(grid.children()[0], 0, {{0, 0}, {50, minimum ? 48.f : 45.f}});
  grid_test::expect(root, 1, {{50, minimum ? 28.f : 0.f}, {50, 20}});
}

void columns() {
  const auto item = parse_grid_placement("width:50%;direction:ltr").value();
  auto sub = grid().grid_template(parse_grid_template(
      "grid:30px / subgrid;direction:rtl;justify-items:last baseline;column-gap:10%").value())
      .col_span_full().child(div().grid_placement(item)).child(div().grid_placement(item));
  auto root = grid().grid_template(parse_grid_template(
      "grid:30px 30px / 100px 100px;justify-items:last baseline").value())
      .child(std::move(sub)).child(div().w(20)).child(div().w(20)).build();
  (void)root->layout({});
  // The reversed subgrid's first item is in the right-hand track.
  const auto& grid = grid_test::grid_node(root);
  grid_test::expect(grid.children()[0], 0, {{155, 0}, {45, 30}});
  grid_test::expect(grid.children()[0], 1, {{45, 0}, {45, 30}});
  grid_test::expect(root, 1, {{45, 30}, {20, 30}});
  grid_test::expect(root, 2, {{155, 30}, {20, 30}});
}
} // namespace

int main() {
  try {
    for (auto gap : {"20px", "10%", "calc(5% + 10px)", "min(30px, 10%)"}) {
      for (auto css : {"height:50%", "min-height:50%", "height:120px;max-height:50%"})
        rows(gap, css, false, false);
      rows(gap, "height:40px", false, true);
      intrinsic_limit(gap, true);
      intrinsic_limit(gap, false);
    }
    rows("24px", "height:50%", true, false);
    rows("10%", "height:50%", true, false);
    nested();
    columns();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
