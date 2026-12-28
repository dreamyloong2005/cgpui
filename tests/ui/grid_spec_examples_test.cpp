// Geometry adapted from selected cases in https://wpt.live/css/css-grid/.
// No DOM, CSS parser or Ahem dependency: fixed boxes stand in for Ahem runs.
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using grid_test::expect;
using T = GridTrack;

// placement/grid-auto-flow-sparse-001.html, first grid.
void sparse() {
  const std::vector<T> tracks{T::px(50), T::px(100), T::px(150), T::px(200)};
  auto g = div().css_grid().grid_cols(tracks).grid_rows(tracks)
      .child(div().row_start(1).col_start(2)).child(div().col_span(2))
      .child(div()).child(div().col_span(2))
      .child(div().col_span(2)).child(div()).build();
  (void)g->layout({});
  expect(g, 0, {{50, 0}, {100, 50}});
  expect(g, 1, {{150, 0}, {350, 50}});
  expect(g, 2, {{0, 50}, {50, 100}});
  expect(g, 3, {{50, 50}, {250, 100}});
  expect(g, 4, {{0, 150}, {150, 150}});
  expect(g, 5, {{150, 150}, {150, 150}});
}

// implicit-grids/grid-implicit-tracks-before-explicit-001.html.
void negative() {
  auto g = div().css_grid().grid_cols({T::px(100)}).grid_rows({T::px(50)})
      .justify_content(GridDistribution::start)
      .child(div().col_start(-3).row_start(-3).child(div().size(10, 10)))
      .child(div().child(div().size(20, 10))).build();
  (void)g->layout({});
  expect(g, 0, {{0, 0}, {10, 10}});
  expect(g, 1, {{10, 0}, {100, 10}});
}

// abspos/empty-grid-001.html. An out-of-flow item can be larger than its
// containing block, but must not contribute to the empty grid's size.
void empty() {
  auto g = div().css_grid().grid_auto_rows({T::px(200)}).grid_auto_cols({T::px(200)})
      .child(div().absolute().size(40, 10)).build();
  auto box = g->layout({});
  if (box.size.width != 0 || box.size.height != 0) {
    throw std::runtime_error("abspos created implicit tracks");
  }
  expect(g, 0, {{0, 0}, {40, 10}});
  auto& children = dynamic_cast<GridElement&>(*g).children();
  children.push_back(div().size(100, 100).build());
  (void)g->layout({});
  children.pop_back();
  box = g->layout({});
  if (box.size.width != 0 || box.size.height != 0) {
    throw std::runtime_error("removed item left stale implicit tracks");
  }
  for (const auto track : {T::px(100), T::fr(), T::auto_size()}) {
    auto single = div().css_grid().grid_rows({track}).build();
    const auto row = single->layout({});
    if (row.size.width != 0 || row.size.height != (track.kind == T::Kind::pixels ? 100 : 0)) {
      throw std::runtime_error("empty row");
    }
  }
}
} // namespace

int main() {
  try {
    sparse();
    negative();
    empty();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
