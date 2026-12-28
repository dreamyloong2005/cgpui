#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using grid_test::expect;

ElementBuilder fill(std::string_view css) {
  return div().absolute().grid_placement(parse_grid_placement(css).value()).inset({});
}

void overflowing_tracks(bool vertical, bool rtl) {
  auto spec = parse_grid_template("grid:40px 80px / 80px [middle] 80px").value();
  if (vertical) spec.writing_mode = GridWritingMode::vertical_rl;
  spec.rtl = rtl;
  auto root = grid().grid_template(spec).size(100, 100).p(5)
      .child(fill("grid-column:middle / auto"))
      .child(fill("grid-area:2/2/auto/auto"))
      .child(fill("grid-area:2/2/3/3"))
      .child(fill("grid-column:2 / 9"))
      .child(fill("grid-column:auto / 2"))
      .child(fill("grid-area:auto"))
      .child(fill("grid-column:span 2 / span 3"))
      .child(fill("grid-column:missing / auto")).build();
  const auto physical = [=](float x, float y, float w, float h) {
    if (rtl) x = 110 - x - w;
    return vertical ? Rect{{110 - y - h, x}, {h, w}} : Rect{{x, y}, {w, h}};
  };
  // Grid 2 §10.1: a real line plus auto uses the scrollable padding
  // edge. A fully auto axis stays at the scrollport (CSSWG #13930).
  for (auto host : {GridLayoutHost::normal, GridLayoutHost::scrollport}) {
    const auto result = grid_test::grid_node(root).layout_grid({}, host);
    expect(root, 0, physical(85, 0, 85, 110));
    expect(root, 1, physical(85, 45, 85, 85));
    expect(root, 2, physical(85, 45, 80, 80));
    expect(root, 3, physical(85, 0, 85, 110));
    expect(root, 4, physical(0, 0, 85, 110));
    for (int i = 5; i < 8; ++i) expect(root, i, physical(0, 0, 110, 110));
    if (result.columns.sizes.size() != 2 || result.rows.sizes.size() != 2)
      throw std::runtime_error("positioned box added implicit tracks");
  }
}

void flow_only() {
  // The implicit line named 'extra' is created by the first child.
  // Content at its far edge extends beyond the grid itself. Neither a
  // preceding nor a previously laid-out absolute may change this basis.
  auto root = div().css_grid().size(100, 40).pl(2).pr(7)
      .grid_cols({GridTrack::px(90)}).grid_auto_cols({GridTrack::px(30)})
      .child(div().col_start(2).size(50, 10))
      .child(div().absolute().size(250, 10).left(0))
      .child(fill("grid-column:extra / auto"))
      .child(fill("grid-column:1 / auto"))
      .child(fill("grid-column:1 / extra")).build();
  for (int pass = 0; pass < 2; ++pass) {
    const auto state = grid_test::grid_node(root).layout_grid({});
    expect(root, 2, {{122, 0}, {27, 40}});
    expect(root, 3, {{2, 0}, {147, 40}});
    expect(root, 4, {{2, 0}, {120, 40}});
    if (state.scroll_size.width != 250 || state.columns.sizes.size() != 2)
      throw std::runtime_error("final overflow must still include the absolute child");
  }
}

void shared_lines() {
  const auto tracks = parse_grid_template("grid:30px / 20px [line] 30px 40px").value();
  auto root = grid().grid_template(tracks)
      .child(div().css_grid().subgrid_cols().col_span_full().px(5)
          .child(div().col_start("line").size(90, 10))
          .child(fill("grid-column:line / auto"))
          .child(fill("grid-column:line / -1"))).build();
  (void)root->layout({});
  const auto& sub = grid_test::grid_node(root).children()[0];
  // The inherited line remains at 20px. Only auto reaches beyond the
  // signed subgrid end, to the far edge of the in-flow child plus padding.
  expect(sub, 1, {{20, 0}, {95, 30}});
  expect(sub, 2, {{20, 0}, {65, 30}});
}

} // namespace

int main() {
  try {
    for (bool vertical : {false, true})
      for (bool rtl : {false, true}) overflowing_tracks(vertical, rtl);
    flow_only();
    shared_lines();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
