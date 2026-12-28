#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using B = GridBreak;
using F = GridFragmentainer;

void before() {
  const auto root = grid().grid_template(parse_grid_template("grid:50px 100px / 50px").value())
      .child(div())
      .child(div().grid_breaks({.before=B::avoid})
          .child(div().absolute().grid_breaks({.before=B::page}))
          .child(div().grid_breaks({.before=B::column}))
          .child(div().grid_breaks({.before=B::region}))).build();
  const auto& node = grid_test::grid_node(root);
  const auto state = node.layout_grid({});
  if (state.break_points(F::column).at(1) != B::force || state.row_breaks.at(1) != B::avoid ||
      state.break_points(F::region).at(1) != B::avoid || state.break_points(F::column, true).front() != B::avoid ||
      node.children()[1]->grid_placement().breaks.before != B::avoid)
    throw std::runtime_error("first in-flow child must override avoidance only on the matching axis and host");
  const auto pages = state.fragments(200, 200, F::column).value();
  if (pages.size() != 2 || !pages.front().forced_after || pages.front().clip.size.height != 50)
    throw std::runtime_error("a fitting row still needs a forced break");
}

void after() {
  const auto root = grid().grid_template(parse_grid_template("grid:50px 100px / 50px").value())
      .child(div().grid_breaks({.after=B::avoid})
          .child(div().child(div().grid_breaks({.after=B::column})))
          .child(div().absolute().grid_breaks({.after=B::page})))
      .child(div()).build();
  const auto& node = grid_test::grid_node(root);
  const auto state = node.layout_grid({});
  if (state.break_points(F::column).at(1) != B::force || state.row_breaks.at(1) != B::avoid)
    throw std::runtime_error("last block descendant did not force the grid row");
  auto& wrapper = dynamic_cast<StyledElement&>(*node.children()[0]);
  dynamic_cast<StyledElement&>(*wrapper.children()[0]).children()[0]->set_grid_placement({});
  if (node.layout_grid({}).break_points(F::column).at(1) != B::avoid)
    throw std::runtime_error("propagated edge survived removing the descendant declaration");
}

void nested() {
  const auto root = grid().grid_template(parse_grid_template("grid:20px 20px / 20px").value())
      .child(grid().grid_template(parse_grid_template("grid:auto / 10px 10px").value())
          .child(div()).child(div().child(div().grid_breaks({.after=B::right}))))
      .child(div()).build();
  const auto state = grid_test::grid_node(root).layout_grid({});
  if (state.row_breaks.at(1) != B::force || grid_page_sides(state).at(1) != B::right ||
      state.fragments(100).value().size() != 3)
    throw std::runtime_error("nested standalone Grid lost a non-leading peer's block edge or page side");
}
} // namespace

int main() {
  int failures = 0;
  for (auto check : {before, after, nested}) {
    try { check(); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; ++failures; }
  }
  return failures;
}
