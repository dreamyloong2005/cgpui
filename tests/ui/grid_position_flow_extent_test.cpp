#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using grid_test::expect;

ElementBuilder cover() {
  return div().absolute().grid_placement(parse_grid_placement("grid-area:1/1").value()).inset({});
}

void flow_margin(bool reverse) {
  auto tracks = parse_grid_template("grid:50px / 50px;place-items:start").value();
  if (reverse) {
    tracks.writing_mode = GridWritingMode::vertical_rl;
    tracks.rtl = true;
  }
  auto moving = div().size(80, 90).m(3).relative();
  moving = reverse ? std::move(moving).right(20).bottom(30) : std::move(moving).left(20).top(30);
  const float sign = reverse ? -1.0F : 1.0F;
  auto transformed = div().style(Style{}.with_transform(AffineTransform::translation(
      sign * 150, sign * 160))).size(10, 10).col_start(1).row_start(1);
  auto nested = div().css_grid().size(20, 20).col_start(1).row_start(1)
      .grid_template(tracks).child(div().size(180, 190));
  auto root = grid().grid_template(tracks).size(50, 50).p(4)
      .child(std::move(moving).col_start(1).row_start(1))
      .child(std::move(transformed)).child(std::move(nested)).child(cover()).build();
  // CSS Position 4 §2: unlike final scroll overflow, the containing
  // block sees the aligned margin box before relative shifts, transforms
  // or overflow propagated through an in-flow child.
  const auto state = grid_test::grid_node(root).layout_grid({});
  expect(root, 3, {{reverse ? -36.F : 4.F, reverse ? -46.F : 4.F}, {90, 100}});
  if (state.scroll_size.width != 184 || state.scroll_size.height != 194)
    throw std::runtime_error("final scrollable overflow lost descendant geometry");
}

void signed_track(bool row, bool reverse, bool occupied) {
  auto local = parse_grid_template(row ? "grid:subgrid / 20px" : "grid:20px / subgrid").value();
  if (row && reverse) local = parse_grid_template(
      "grid:20px / subgrid;writing-mode:vertical-rl;direction:rtl").value();
  if (!row) local.rtl = reverse;
  auto panel = grid().grid_template(local).col_span_full().row_span_full().border_1();
  if (row) panel = reverse ? std::move(panel).pt(33).pb(10) : std::move(panel).pt(10).pb(33);
  else panel = reverse ? std::move(panel).pl(33).pr(10) : std::move(panel).pl(10).pr(33);
  panel = std::move(panel).child(cover());
  if (occupied) panel = std::move(panel).child(div().col_start(1).row_start(1).size(200, 200));
  auto root = grid().grid_template(parse_grid_template(row
      ? "grid:repeat(8,30px) / 22px" : "grid:22px / repeat(8,30px)").value())
      .child(std::move(panel)).build();
  (void)root->layout({});
  // The last signed track is negative. An empty shared axis cannot
  // accrue trailing padding twice, but a margin box gets it once.
  const float length = occupied ? 233.F : 228.F;
  const float start = reverse ? 229.F - length : 11.F;
  const auto& shared = grid_test::grid_node(root).children()[0];
  if (!occupied) expect(shared, 0, row ? Rect{{1, start}, {20, length}} : Rect{{start, 1}, {length, 20}});
  else {
    const auto box = grid_test::grid_node(shared).children()[0]->layout_bounds().value();
    if ((row ? box.size.height : box.size.width) != length)
      throw std::runtime_error("in-flow item lost end padding");
  }
}
} // namespace

int main() {
  try {
    for (bool reverse : {false, true}) {
      flow_margin(reverse);
      for (bool row : {false, true})
        for (bool occupied : {false, true}) signed_track(row, reverse, occupied);
    }
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
