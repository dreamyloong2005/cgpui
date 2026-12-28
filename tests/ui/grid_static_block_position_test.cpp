#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void check(const Element& child, Rect expected) {
  const auto r = child.layout_bounds().value();
  if (r.origin.x != expected.origin.x || r.origin.y != expected.origin.y ||
      r.size.width != expected.size.width || r.size.height != expected.size.height)
    throw std::runtime_error("positioned descendant: " + std::to_string(r.origin.x) + ", " +
        std::to_string(r.origin.y) + " " + std::to_string(r.size.width) + "x" +
        std::to_string(r.size.height));
}

// Grid §10.1 depends on which box establishes the containing block, not
// whether the absolute is an immediate child of that box. z-index:0
// establishes a stacking context, but does not establish an absolute CB.
void containing(bool css, bool relative, bool nested) {
  auto grid = css ? GridTemplate::css() : GridTemplate{};
  grid.columns = {GridTrack::px(30), GridTrack::px(50)};
  grid.rows = {GridTrack::px(20), GridTrack::px(40)};
  auto abs = div().absolute().grid_placement(parse_grid_placement("grid-area:1/1/2/2").value())
      .left(0).top(0).w_pct(100).h_pct(100).build();
  const auto& leaf = *abs;
  auto item = relative ? div().relative() : div().z_index(0);
  if (nested) abs = div().child(std::move(abs)).build();
  auto root = div().grid_template(grid)
      .child(std::move(item).col_start(2).row_start(2).child(std::move(abs))).build();
  for (int i = 0; i < 2; ++i) {
    const auto state = grid_test::grid_node(root).layout_grid({});
    if (state.columns.sizes.size() != 2 || state.rows.sizes.size() != 2)
      throw std::runtime_error("out-of-flow descendant changed the grid");
    const Rect expected = css && !relative ? Rect{{0, 0}, {30, 20}} : Rect{{30, 20}, {50, 40}};
    check(leaf, expected);
    root->offset_layout({9, 7});
    check(leaf, {{expected.origin.x + 9, expected.origin.y + 7}, expected.size});
  }
}

void anchors() {
  auto p = parse_grid_placement("grid-area:1/1/2/2").value();
  auto horizontal = div().absolute().grid_placement(p).left(2).w_pct(50).h_pct(50).build();
  auto vertical = div().absolute().grid_placement(p).bottom(2).w_pct(50).h_pct(50).build();
  p.external_containing_block = Rect{{-5, -8}, {200, 100}};
  auto outside = div().absolute().grid_placement(p).w_pct(50).h_pct(50).build();
  auto fixed = div().fixed().grid_placement(p).left(2).top(3).size(9, 8).build();
  const auto& x = *horizontal;
  const auto& y = *vertical;
  const auto& outer = *outside;
  const auto& viewport = *fixed;
  auto root = div().grid_template(parse_grid_template("grid:20px 40px / 30px 50px").value())
      .p(5).child(div().row_start(2).col_start(2).p(3).child(div().size(6, 7))
          .child(std::move(horizontal)).child(std::move(vertical))
          .child(std::move(outside)).child(std::move(fixed))).build();
  (void)root->layout({});
  // Static position follows preceding in-flow content. Percentages
  // still use the Grid area or the explicitly supplied external frame.
  check(x, {{7, 35}, {15, 10}});
  check(y, {{38, 13}, {15, 10}});
  check(outer, {{38, 35}, {100, 50}});
  check(viewport, {{-3, -5}, {9, 8}});
}

void nested_relative() {
  auto abs = div().absolute().col_start(1).col_end(2).inset({}).build();
  const auto& leaf = *abs;
  auto root = div().grid_template(parse_grid_template("grid:20px 40px / 30px 50px").value())
      .child(div().row_start(2).col_start(2).p(3)
          .child(div().relative().size(17, 15).child(std::move(abs)))).build();
  (void)root->layout({});
  check(leaf, {{33, 23}, {17, 15}});
}
} // namespace

int main() {
  try {
    containing(false, false, false);
    for (bool nested : {false, true}) {
      containing(true, true, nested);
      containing(true, false, nested);
    }
    anchors();
    nested_relative();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
