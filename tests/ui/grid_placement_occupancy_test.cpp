#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using Flow = GridAutoFlow;

// Grid 2 §§5.4, 8.5, 9. In logical flow order:
//   AAA|BB    B is locked to the first row and spans two rows.
//   DD.|BB    Its second cell in the shared grid must also be occupied
//   ...       when B is forced back onto the last track of each row.
void check(Flow flow, bool shared, bool partial, bool pinned) {
  const bool transpose = flow == Flow::column || flow == Flow::column_dense;
  const auto tracks = parse_grid_template(
      "grid:repeat(3, 10px) / repeat(3, 10px);grid-auto-rows:10px;grid-auto-columns:10px").value();
  const auto local = shared ? parse_grid_template("grid:subgrid / subgrid").value() : tracks;
  const auto item = [transpose](std::string row, std::string col) {
    if (transpose) std::swap(row, col);
    return div().grid_placement(parse_grid_placement("grid-row:" + row + ";grid-column:" + col).value());
  };
  auto panel = grid().grid_template(local).grid_auto_flow(flow)
      .child(item("auto", pinned ? "3" : "auto")) // C: placed in step 4 despite being first.
      .child(item("1 / span 2", "span 2"))        // B: step 2.
      .child(item("1", partial ? "1 / 3" : "1 / 4"))
      .child(item("2", "1 / 3"));
  auto root = shared ? grid().grid_template(tracks)
      .child(std::move(panel).col_span_full().row_span_full()).build() : std::move(panel).build();
  (void)root->layout({});
  const auto& inner = shared ? grid_test::grid_node(root).children()[0] : root;
  const auto rect = [transpose](float x, float y, float w, float h) {
    return transpose ? Rect{{y, x}, {h, w}} : Rect{{x, y}, {w, h}};
  };
  grid_test::expect(inner, 1, rect(shared || partial ? 20 : 30, 0, shared ? 10 : 20, 20));
  // A standalone grid can extend beyond the third column. Otherwise B
  // occupies that column and C must skip both rows, even in dense mode.
  if (shared || partial) grid_test::expect(inner, 0, rect(pinned ? 20 : 0, 20, 10, 10));
  else grid_test::expect(inner, 0, rect(20, 10, 10, 10));
}

void dense_restart(bool transpose, bool shared) {
  // Step 4: no two consecutive free tracks in either row. In a subgrid
  // the two-track item comes back to row 2, so dense must skip its cells.
  const auto tracks = parse_grid_template(transpose
      ? "grid:repeat(5, 10px) / 10px 10px;grid-auto-columns:10px"
      : "grid:10px 10px / repeat(5, 10px);grid-auto-rows:10px").value();
  const auto local = shared ? parse_grid_template("grid:subgrid / subgrid").value() : tracks;
  auto panel = grid().grid_template(local)
      .grid_auto_flow(transpose ? Flow::column_dense : Flow::row_dense)
      .child(transpose ? div().col_start(1).row_span_full() : div().row_start(1).col_span_full())
      .child(div().col_start(2).row_start(2))
      .child(transpose ? div().col_start(2).row_start(4) : div().row_start(2).col_start(4))
      .child(transpose ? div().row_span(2) : div().col_span(2))
      .child(div());
  auto root = shared ? grid().grid_template(tracks)
      .child(std::move(panel).col_span_full().row_span_full()).build() : std::move(panel).build();
  (void)root->layout({});
  const auto& inner = shared ? grid_test::grid_node(root).children()[0] : root;
  const float row = shared ? 10.0F : 20.0F;
  const float first_free = shared ? 20.0F : 0.0F;
  grid_test::expect(inner, 3, transpose ? Rect{{row, 0}, {10, 20}} : Rect{{0, row}, {20, 10}});
  grid_test::expect(inner, 4, transpose ? Rect{{10, first_free}, {10, 10}}
                                        : Rect{{first_free, 10}, {10, 10}});
}

// §8.5 step 4: skip blocked rows, not adjacent columns. The second
// obstacle only enters the candidate span after passing the first one.
void pinned_span(Flow flow) {
  const bool transpose = flow == Flow::column || flow == Flow::column_dense;
  const auto pinned = [transpose](int col, int row, int span) {
    return transpose ? div().row_start(col).col_start(row).col_span(span)
                     : div().col_start(col).row_start(row).row_span(span);
  };
  auto root = grid().grid_auto_flow(flow).grid_auto_cols({GridTrack::px(1)})
      .grid_auto_rows({GridTrack::px(1)}).child(pinned(1, 1, 8000)).child(pinned(2, 1, 7000))
      .child(pinned(2, 0, 7000)).child(pinned(2, 7002, 1)).build();
  (void)root->layout({});
  grid_test::expect(root, 2, transpose ? Rect{{7002, 1}, {2997, 1}} : Rect{{1, 7002}, {1, 2997}});
}

} // namespace

int main() {
  try {
    for (auto flow : {Flow::row, Flow::row_dense, Flow::column, Flow::column_dense}) {
      pinned_span(flow);
      for (bool shared : {false, true})
        for (bool partial : {false, true})
          for (bool pinned : {false, true}) check(flow, shared, partial, pinned);
    }
    for (bool transpose : {false, true})
      for (bool shared : {false, true}) dense_restart(transpose, shared);
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
