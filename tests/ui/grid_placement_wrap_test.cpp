#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using Flow = GridAutoFlow;

void wrap(Flow flow) {
  const bool transpose = flow == Flow::column || flow == Flow::column_dense;
  const bool dense = flow == Flow::column_dense || flow == Flow::row_dense;
  auto root = [flow] {
    return grid().grid_auto_flow(flow).grid_auto_cols({GridTrack::px(1)})
        .grid_auto_rows({GridTrack::px(1)});
  };
  auto item = [transpose](int x, int y, int w, int h) {
    return transpose ? div().row_start(x).col_start(y).row_span(w).col_span(h)
                     : div().col_start(x).row_start(y).col_span(w).row_span(h);
  };
  auto check = [transpose](const AnyElement& grid, float x, float y, float w, float h) {
    (void)grid->layout({});
    grid_test::expect(grid, grid_test::grid_node(grid).children().size() - 1,
                      transpose ? Rect{{y, x}, {h, w}} : Rect{{x, y}, {w, h}});
  };

  // The rightmost blocker expires before a narrower, longer one.
  check(root().child(item(1, 1, 3, 4)).child(item(1, 5, 1, 4))
            .child(item(0, 0, 2, 8)).build(), 1, 4, 2, 8);
  // The first of two disjoint blockers frees a slot on row 3.
  check(root().child(item(1, 1, 2, 2)).child(item(3, 3, 2, 5))
            .child(item(0, 0, 2, 6)).build(), 0, 2, 2, 6);
  // Sparse starts partway across the row. The next row can have a
  // free slot to its left, even if the right side stays occupied.
  check(root().child(item(3, 2, 2, 5)).child(item(3, 0, 1, 1))
            .child(item(0, 0, 2, 6)).build(), 0, dense ? 0 : 1, 2, 6);
  // §§5.4, 8.5: tall automatic spans can skip thousands of blocked
  // starts. Clip the placed span, not the search for its first row.
  check(root().child(item(0, 0, 3, 7000)).child(item(0, 0, 1, 7000)).build(),
        0, 7000, 1, 2999);
}
} // namespace

int main() {
  try {
    for (auto flow : {Flow::row, Flow::row_dense, Flow::column, Flow::column_dense}) wrap(flow);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
