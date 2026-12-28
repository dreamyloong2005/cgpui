#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void row(std::string tracks, float height, float basis, float shift) {
  auto root = div().grid_template(parse_grid_template(
      "grid:" + tracks + " / 50px 50px;align-items:baseline").value());
  if (height) root = std::move(root).h(height);
  auto g = std::move(root).child(div().grid_placement(parse_grid_placement("height:50%").value()))
      .child(div().h(20)).build();
  for (int i = 0; i < 2; ++i) {
    const auto snapshot = grid_test::grid_node(g).layout_grid({});
    if (snapshot.rows.sizes.at(0) != basis)
      throw std::runtime_error("wrong row size for " + tracks + ": " + snapshot.rows.resolved_css());
    grid_test::expect(g, 0, {{0, 0}, {50, basis/2}});
    grid_test::expect(g, 1, {{50, shift}, {50, 20}});
  }
}

void span() {
  const auto pos = parse_grid_placement("height:50%;grid-row:1/3").value();
  auto g = div().grid_template(parse_grid_template(
      "grid:20px 20px / 50px 50px;align-content:space-between;align-items:baseline").value())
      .h(140).child(div().grid_placement(pos)).child(div().h(20)).build();
  (void)g->layout({});
  // The actual 100px distributed gutter is part of the percentage basis.
  grid_test::expect(g, 0, {{0, 0}, {50, 70}});
  grid_test::expect(g, 1, {{50, 50}, {50, 20}});
}

void shared() {
  auto g = div().grid_template(parse_grid_template(
      "grid:minmax(0,1fr) / 50px 50px;align-items:baseline").value()).h(120)
      .child(div().css_grid().subgrid_rows().pt(10).pb(20).align_items(GridAlign::baseline)
          .child(div().grid_placement(parse_grid_placement("height:50%").value())))
      .child(div().h(20)).build();
  (void)g->layout({});
  const auto& child = grid_test::grid_node(g).children().front();
  grid_test::expect(child, 0, {{0, 10}, {50, 45}});
  grid_test::expect(g, 1, {{50, 35}, {50, 20}});
}

void column() {
  auto g = div().grid_template(parse_grid_template(
      "grid:20px 20px / minmax(0,1fr);justify-items:last baseline").value()).w(100)
      .child(div().grid_placement(parse_grid_placement("width:50%").value()))
      .child(div().w(20)).build();
  (void)g->layout({});
  // Both synthesized alphabetic baselines are at the left border.
  grid_test::expect(g, 0, {{50, 0}, {50, 20}});
  grid_test::expect(g, 1, {{50, 20}, {20, 20}});
}
} // namespace

int main() {
  try {
    row("minmax(10px,100px)", 80, 80, 20);
    row("minmax(10px,100px)", 0, 100, 30);
    row("minmax(0,1fr)", 100, 100, 30);
    row("minmax(0,1fr) minmax(0,1fr)", 100, 50, 5);
    row("minmax(0,1fr)", 0, 20, 0);
    row("auto", 100, 100, 0);
    row("100px", 100, 100, 30);
    span();
    shared();
    column();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
