#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// §7.3.2 and §9: the local area has no cells in the two shared columns,
// but still names the edges of the first two rows. Also transpose the case.
void local_area(bool transpose, bool both, bool nested) {
  const auto parent = parse_grid_template(transpose
      ? "grid:10px 20px 30px / 20px 25px 30px"
      : "grid:20px 25px 30px / 10px 20px 30px").value();
  const std::string axis = both ? "subgrid" : "20px 25px 30px";
  const auto sub = parse_grid_template(transpose
      ? "grid:subgrid / " + axis + ";grid-template-areas:'. . .' '. . .' 'a a .'"
      : "grid:" + axis + " / subgrid;grid-template-areas:'. . a' '. . a' '. . .'").value();
  const auto span = parse_grid_placement(transpose
      ? "grid-column:a-start / a-end" : "grid-row:a-start / a-end").value();
  const auto control = parse_grid_placement(transpose
      ? "grid-area:1 / 3 / a-start / 4" : "grid-area:3 / 1 / 4 / a-start").value();
  const auto children = [&](GridTemplate t) {
    if (transpose) t.flow = GridAutoFlow::column;
    return grid().grid_template(t)
        .child(div().grid_placement(span)).child(div().grid_placement(span))
        .child(div().grid_placement(control));
  };
  auto box = nested ? grid().grid_template(sub).child(
      children(parse_grid_template("grid:subgrid / subgrid").value()).col_span_full().row_span_full())
      : children(sub);
  auto root = grid().grid_template(parent)
      .child(std::move(box).col_span(transpose ? 3 : 2).row_span(transpose ? 2 : 3)).build();
  const auto frame = grid_test::grid_node(root).layout_grid({});
  const auto& outer = grid_test::grid_node(root).children().front();
  const auto& host = nested ? grid_test::grid_node(outer).children().front() : outer;
  const auto& used = frame.subgrids.at(0);
  if ((transpose ? used.rows : used.columns).resolved_css() != "subgrid [] [] []" ||
      (transpose ? used.columns : used.rows).sizes.size() != 3)
    throw std::runtime_error("clipped area leaked local names or caused extra tracks");
  if (transpose) {
    grid_test::expect(host, 0, {{0, 0}, {45, 10}});
    grid_test::expect(host, 1, {{0, 10}, {45, 20}});
    grid_test::expect(host, 2, {{45, 0}, {30, 30}});
  } else {
    grid_test::expect(host, 0, {{0, 0}, {10, 45}});
    grid_test::expect(host, 1, {{10, 0}, {20, 45}});
    grid_test::expect(host, 2, {{0, 45}, {30, 30}});
  }
}
} // namespace

int main() {
  try {
    for (bool transpose : {false, true})
      for (bool both : {false, true})
        for (bool nested : {false, true}) local_area(transpose, both, nested);
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
