#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using grid_test::expect;

ElementBuilder fill(std::string_view css) {
  return div().absolute().inset({}).w_pct(100).h_pct(100)
      .grid_placement(parse_grid_placement(css).value());
}

void interior(bool distribute, bool vertical, bool rtl) {
  auto spec = parse_grid_template(
      "grid:repeat(auto-fit,20px) / repeat(auto-fit,20px);gap:5px").value();
  if (distribute) spec.align_content = spec.justify_content = GridDistribution::space_between;
  if (vertical) spec.writing_mode = GridWritingMode::vertical_rl;
  spec.rtl = rtl;
  auto root = grid().grid_template(spec).size(100, 100).p(5)
      .child(div().row_start(1).col_start(1))
      .child(div().row_start(4).col_start(4))
      .child(fill("grid-area:2/2/auto/auto"))
      .child(fill("grid-area:auto/auto/3/3"))
      .child(fill("grid-area:2/2/4/4"))
      .child(fill("grid-area:3/3/5/5"))
      .child(fill("grid-area:1/1/3/3"))
      .child(fill("grid-area:span 2/span 2/4/4")).build();
  const auto state = grid_test::grid_node(root).layout_grid({});
  const std::vector<float> tracks{20, 0, 0, 20};
  if (state.columns.sizes != tracks || state.rows.sizes != tracks)
    throw std::runtime_error("out-of-flow boxes kept auto-fit tracks open");

  // Grid §11.1: lines 2, 3 and 4 share the same gutter. Starts use its
  // far edge; ends use its near edge. A collapsed-only span is zero.
  const auto box = [=](float start, float extent) {
    const float end = 110 - start - extent;
    const float in = rtl ? end : start;
    return Rect{vertical ? Point{end, in} : Point{in, start}, {extent, extent}};
  };
  const float far = distribute ? 85.f : 30.f;
  expect(root, 2, box(far, 110 - far));
  expect(root, 3, box(0, 25));
  expect(root, 4, box(far, 0));
  expect(root, 5, box(far, 20));
  expect(root, 6, box(5, 20));
  expect(root, 7, box(far, 0));
}

void outer() {
  // No gutter survives if the run touches an edge of the implicit grid.
  auto root = grid().grid_template(parse_grid_template(
      "grid:20px / repeat(auto-fit,20px);gap:5px;justify-content:center").value())
      .size(100, 20).child(div().col_start(2))
      .child(fill("grid-column:1/auto"))
      .child(fill("grid-column:3/auto"))
      .child(fill("grid-column:auto/4")).build();
  (void)root->layout({});
  expect(root, 1, {{40, 0}, {60, 20}});
  expect(root, 2, {{60, 0}, {40, 20}});
  expect(root, 3, {{0, 0}, {60, 20}});
}

void zero_but_not_collapsed() {
  // An explicit zero track still separates two different gutters, even
  // when its lines are shared into a subgrid.
  auto root = grid().grid_template(parse_grid_template("grid:20px / 20px 0px 20px;gap:5px").value())
      .child(div().css_grid().subgrid_cols().col_span_full().child(fill("grid-column:2/4")))
      .child(fill("grid-column:2/4")).build();
  (void)root->layout({});
  expect(root, 1, {{25, 0}, {25, 20}});
  expect(grid_test::grid_node(root).children()[0], 0, {{25, 0}, {25, 20}});
}

} // namespace

int main() {
  try {
    for (bool distribute : {false, true})
      for (bool vertical : {false, true})
        for (bool rtl : {false, true}) interior(distribute, vertical, rtl);
    outer();
    zero_but_not_collapsed();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
