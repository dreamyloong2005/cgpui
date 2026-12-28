#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using B = GridBreak;
using F = GridFragmentainer;

void nested() {
  // Only the leading/trailing outer edge of a nested grid can force
  // sibling tracks to break. Its two inner breaks stay in a parallel flow.
  auto root = grid().grid_template(parse_grid_template("grid:repeat(4,20px) / repeat(3,30px)").value())
      .child(grid().row_start(2).row_span(2).col_start(2)
          .grid_template(parse_grid_template("grid:20px 20px / repeat(3,10px)").value())
          .grid_breaks({.before=B::avoid_page})
          .child(div().row_start(1).col_start(2).grid_breaks({.before=B::page, .after=B::region}))
          .child(div().row_start(2).col_start(2).grid_breaks({.before=B::page, .after=B::column})))
      .child(div().row_start(2).col_start(3)).build();
  const auto& grid = grid_test::grid_node(root);
  const auto state = grid.layout_grid({});
  if (!state.subgrids.empty() || grid.children().front()->grid_placement().breaks.before != B::avoid_page)
    throw std::runtime_error("propagation changed authored values or leaked standalone snapshots");
  const auto pages = state.fragments(100).value();
  const auto cols = state.fragments(100, 100, F::column).value();
  if (pages.size() != 2 || !pages.front().forced_after || pages.front().clip.size.height != 20 ||
      cols.size() != 2 || !cols.front().forced_after || cols.front().clip.size.height != 60 ||
      state.fragments(100, 100, F::region).value().size() != 1)
    throw std::runtime_error("nested Grid first/last row not propagated in matching context");
  const auto across = state.break_points(F::page, true);
  if (across.at(1) != B::avoid || across.at(2) != B::automatic)
    throw std::runtime_error("row-only break leaked into parent column axis");
}

void subgrid() {
  const auto root = grid().grid_template(parse_grid_template("grid:repeat(4,20px) / 20px").value())
      .child(grid().grid_template(parse_grid_template("grid:subgrid / 20px").value())
          .row_start(2).row_span(2)
          .child(grid().row_start(1).grid_template(parse_grid_template("grid:20px / 20px").value())
              .child(div().grid_breaks({.before=B::avoid_column, .after=B::page})))
          .child(div().row_start(2).grid_breaks({.after=B::region}))).build();
  const auto state = grid_test::grid_node(root).layout_grid({});
  const auto& child = state.subgrids.at(0);
  if (child.row_breaks.at(1) != B::force || child.break_points(F::column).front() != B::avoid ||
      state.break_points(F::column).at(1) != B::avoid || state.break_points(F::region).at(3) != B::force ||
      state.row_breaks.at(2) != B::automatic)
    throw std::runtime_error("nested subgrid dropped its outer request or exported a non-edge break");
}

void orthogonal() {
  const auto root = grid().grid_template(parse_grid_template("grid:repeat(3,30px) / 30px").value())
      .child(grid().grid_template(parse_grid_template(
          "grid:repeat(3,10px) / repeat(3,10px);writing-mode:vertical-lr").value()).row_start(2)
          .child(div().row_start(2).col_start(1).grid_breaks({.before=B::page}))
          .child(div().row_start(2).col_start(2).grid_breaks({.after=B::column}))).build();
  const auto state = grid_test::grid_node(root).layout_grid({});
  if (state.row_breaks.at(1) != B::force || state.break_points(F::page, true).front() != B::automatic ||
      state.break_points(F::column).at(2) != B::automatic)
    throw std::runtime_error("orthogonal Grid did not propagate the physical fragmentation axis");
}
} // namespace

int main() {
  int failures = 0;
  for (auto check : {nested, subgrid, orthogonal}) {
    try {
      check();
    } catch (const std::exception& error) {
      ++failures;
      std::cerr << error.what() << '\n';
    }
  }
  return failures;
}
