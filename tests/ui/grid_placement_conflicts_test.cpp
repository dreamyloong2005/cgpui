#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void placement(std::string_view css, Rect expected, bool subgrid = true) {
  const auto parent = parse_grid_template(
      "grid-template-columns:20px [split alias] 20px 20px 20px;"
      "grid-template-rows:15px [split alias] 15px 15px 15px").value();
  const auto local = parse_grid_template(
      "grid-template-columns:subgrid [a] [b] [c];"
      "grid-template-rows:subgrid repeat(4, [r])").value();
  auto nested = subgrid ? grid().grid_template(local) : div();
  auto root = grid().grid_template(parent)
      .child(std::move(nested).grid_placement(parse_grid_placement(css).value())).build();
  (void)root->layout({});
  grid_test::expect(root, 0, expected);
}

void coincident_lines() {
  // Grid 2 §§8, 8.3.1, 9: removing the end leaves an automatic span.
  // Count local line sets, even if the references only coincide after lookup.
  constexpr Rect two_by_three{{20, 15}, {40, 45}};
  placement("grid-column:2/auto;grid-row:2/auto", two_by_three);
  placement("grid-column:2/2;grid-row:2/-4", two_by_three);
  placement("grid-column:split;grid-row:alias/split", two_by_three);
  placement("grid-area:split", two_by_three);
  placement("grid-area:split", {{20, 15}, {20, 15}}, false);
}

void span_precedence() {
  // Reversed endpoints are swapped, not discarded. Two spans retain the
  // start span; a remaining named span with no anchor is explicitly one.
  placement("grid-column:3/2;grid-row:4/2", {{20, 15}, {20, 30}});
  placement("grid-column:span 2 split / span 2;grid-row:span 2 / span split",
            {{0, 0}, {20, 30}});
  placement("grid-column:2/span 1;grid-row:span 1/3", {{20, 15}, {20, 15}});
}

void locked_subgrid_overflow() {
  // §8.5 step 2 can place a fourth locked item outside the shared grid.
  // §9 clamps it to the edge; step 4 must still wrap at three tracks.
  using Flow = GridAutoFlow;
  for (auto flow : {Flow::row, Flow::row_dense, Flow::column, Flow::column_dense}) {
    const bool transpose = flow == Flow::column || flow == Flow::column_dense;
    auto shared = grid().subgrid_cols().subgrid_rows().col_span_full().row_span_full()
        .grid_auto_flow(flow);
    for (int i = 0; i < 4; ++i)
      shared = std::move(shared).child(transpose ? div().col_start(1) : div().row_start(1));
    for (int i = 0; i < 6; ++i) shared = std::move(shared).child(div());
    auto root = grid().grid_cols(3).grid_rows(3).size(60, 45).child(std::move(shared)).build();
    (void)root->layout({});
    const auto& inner = grid_test::grid_node(root).children()[0];
    for (int i = 0; i < 10; ++i) {
      const int cell = i < 3 ? i : i - 1;
      const int x = transpose ? cell / 3 : cell % 3;
      const int y = transpose ? cell % 3 : cell / 3;
      grid_test::expect(inner, i, {{20.0F * x, 15.0F * y}, {20, 15}});
    }
  }
}

} // namespace

int main() {
  try {
    coincident_lines();
    span_precedence();
    locked_subgrid_overflow();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
