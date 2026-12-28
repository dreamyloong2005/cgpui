#include "grid_test_support.hpp"

#include <iostream>
#include <limits>

namespace {
using namespace cgpui;
using grid_test::expect;
using grid_test::grid_node;
using T = GridTrack;

void recommended_range() {
  // css/css-grid/grid-definition/grid-limits-001.html
  const auto tracks = parse_grid_template(
      "grid-template-rows:repeat(9999,1px);grid-template-columns:repeat(9999,1px)").value();
  auto g = grid().grid_template(tracks).child(div()).child(div()).build();
  auto size = g->layout({}).size;
  if (size.width != 9999 || size.height != 9999)
    throw std::runtime_error("recommended explicit grid size");

  auto implicit = grid().grid_auto_cols({T::px(1)}).grid_auto_rows({T::px(1)})
      .child(div().col_end(10000).row_end(10000))
      .child(div().col_start(-10000).row_start(-10000)).build();
  const auto state = grid_node(implicit).layout_grid({});
  if (state.box.size.width != 19998 || state.box.size.height != 19998 ||
      state.columns.explicit_start != 9999 || state.rows.explicit_start != 9999)
    throw std::runtime_error("signed implicit grid limits");
  expect(implicit, 0, {{19997, 19997}, {1, 1}});
  expect(implicit, 1, {{0, 0}, {1, 1}});
}

void clipped_areas() {
  // A far endpoint may have a span bringing it back inside the grid.
  // Resolve the range first, then clamp it to the supported interval.
  constexpr int min = std::numeric_limits<int>::min();
  constexpr int max = std::numeric_limits<int>::max();
  auto g = grid().grid_auto_cols({T::px(1)}).grid_rows({T::px(4)})
      .child(div().row_start(1).col_start(-10000).col_end(10000))
      .child(div().row_start(1).col_start(9998).col_end(20000))
      .child(div().row_start(1).col_start(11000).col_end(12000))
      .child(div().row_start(1).col_start(-12000).col_end(-11000))
      .child(div().row_start(1).col_start(-10004).col_span(7))
      .child(div().row_start(1).col_end(10004).col_span(7))
      .child(div().row_start(1).col_start(min).col_end(max))
      .child(div().row_start(1).col_start("n", min).col_span("n", max))
      .child(div().row_start(1).col_start(max).col_span(max)).build();
  if (g->layout({}).size.width != 19998)
    throw std::runtime_error("unbounded implicit prefix or tail");
  expect(g, 0, {{0, 0}, {19998, 4}});
  expect(g, 1, {{19996, 0}, {2, 4}});
  expect(g, 2, {{19997, 0}, {1, 4}});
  expect(g, 3, {{0, 0}, {1, 4}});
  expect(g, 4, {{0, 0}, {3, 4}});
  expect(g, 5, {{19995, 0}, {3, 4}});
  expect(g, 6, {{0, 0}, {19998, 4}});
  expect(g, 7, {{0, 0}, {19998, 4}});
  expect(g, 8, {{19997, 0}, {1, 4}});
}

void inherited_range() {
  auto g = grid().grid_auto_cols({T::px(1)}).grid_rows({T::px(10)})
      .child(grid().subgrid_cols().col_start(-10000).col_end(10000)
          .grid_rows({T::px(10)}).child(div().col_start(-2).row_start(1))
          .child(div().col_span_full().row_start(1))).build();
  (void)g->layout({});
  const auto& nested = grid_node(g).children().front();
  expect(nested, 0, {{19997, 0}, {1, 10}});
  expect(nested, 1, {{0, 0}, {19998, 10}});
}

void automatic_range() {
  auto g = grid().grid_auto_rows({T::px(1)}).grid_cols({T::px(3)})
      .grid_auto_flow(GridAutoFlow::column)
      .child(div().col_start(1).row_span(1000000))
      .child(div().col_start(1).row_span(1000000)).build();
  (void)g->layout({});
  expect(g, 0, {{0, 0}, {3, 9999}});
  expect(g, 1, {{0, 9998}, {3, 1}});
}

void anchored_subgrids() {
  // §§8, 8.3.1 and 9: count the local lines before §5.4 clips the
  // anchored area. A span of 19999 can reach line 1 from line 20000.
  const auto item = [](std::string placement, std::string lines) {
    return grid().grid_template(parse_grid_template("grid-template-columns:subgrid " + lines).value())
        .grid_placement(parse_grid_placement("grid-row:1;grid-column:" + placement).value());
  };
  // Missing names count from the first implicit line on their side.
  // These two repeats give a span of INT_MAX + 2, reaching -2 and +1
  // from the opposite named anchors before the outer edges are clipped.
  const auto wide = "repeat(2147483647, []) repeat(3, [])";
  auto g = grid().grid_auto_cols({T::px(1)}).grid_rows({T::px(4)})
      .child(item("auto / 20000", "repeat(20000, [])"))
      .child(item("-20000 / -20000", "repeat(20000, [])"))
      .child(item("-2147483648", "repeat(2147483647, []) []"))
      .child(item("auto / 2147483647", "repeat(2147483647, [] [])"))
      .child(item("auto / missing 2147483647", wide))
      .child(item("missing -2147483648 / auto", wide)).build();
  (void)g->layout({});
  expect(g, 0, {{9999, 0}, {9999, 4}});
  expect(g, 1, {{0, 0}, {9999, 4}});
  expect(g, 2, {{0, 0}, {9999, 4}});
  expect(g, 3, {{0, 0}, {19998, 4}});
  expect(g, 4, {{9997, 0}, {10001, 4}});
  expect(g, 5, {{0, 0}, {10000, 4}});
}

} // namespace

int main() {
  try {
    recommended_range();
    clipped_areas();
    inherited_range();
    automatic_range();
    anchored_subgrids();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
