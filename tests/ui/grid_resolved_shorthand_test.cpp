#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void expect_css(std::string_view actual, std::string_view expected) {
  if (actual != expected)
    throw std::runtime_error("expected [" + std::string(expected) + "], got [" + std::string(actual) + "]");
}

void tracks() {
  const auto css = "grid:30px / [s] repeat(2, [a] 1fr [b]) [e]";
  const auto source = parse_grid_template(css).value();
  auto tree = grid().grid_template(source).size(100, 60).build();
  const auto layout = grid_test::grid_node(tree).layout_grid({});
  expect_css(layout.columns.resolved_css(), "[s a] 50px [b a] 50px [b e]");
  expect_css(layout.resolved_template_css(source).value(), "30px / [s a] 50px [b a] 50px [b e]");
  expect_css(layout.resolved_grid_css(source).value(), "30px / [s a] 50px [b a] 50px [b e]");
  // No box was generated for these getters. Keep the computed track list.
  const auto computed = "30px / [s] repeat(2, [a] 1fr [b]) [e]";
  expect_css(grid_css_value(css, "grid-template", {}, true).value(), computed);
  expect_css(GridLayout{}.resolved_template_css(source).value(), computed);
  expect_css(GridLayout{}.resolved_grid_css(source).value(), computed);
}

void areas() {
  auto source = parse_grid_template("grid-template:[s] 'one two' [e] / 20px;grid-auto-columns:15px").value();
  auto tree = grid().grid_template(source).size(100, 60).build();
  const auto layout = grid_test::grid_node(tree).layout_grid({});
  expect_css(layout.resolved_template_css(source).value(), R"([s] "one two" 60px [e] / 20px 15px)");
  expect_css(layout.resolved_grid_css(source).value(), "");
  // The extra implicit row cannot be expressed by a one-string shorthand.
  auto extra = grid().grid_template(source).child(div().row_start(2).size(5, 5)).build();
  const auto two = grid_test::grid_node(extra).layout_grid({});
  expect_css(two.rows.resolved_css(), "[s] 0px [e] 5px");
  expect_css(two.resolved_template_css(source).value(), "");
}

void implicit() {
  const auto source = parse_grid_template("grid:auto-flow dense 2em / repeat(2, 1fr)").value();
  auto tree = grid().grid_template(source).size(100, 60).build();
  const auto empty = grid_test::grid_node(tree).layout_grid({});
  expect_css(empty.resolved_grid_css(source).value(), "auto-flow dense 32px / 50px 50px");
  expect_css(empty.resolved_template_css(source).value(), "none / 50px 50px");
  // A populated implicit axis can no longer be reset to none by grid.
  auto placed = grid().grid_template(source).size(100, 60).child(div().size(10, 20)).build();
  const auto used = grid_test::grid_node(placed).layout_grid({});
  expect_css(used.resolved_template_css(source).value(), "32px / 50px 50px");
  expect_css(used.resolved_grid_css(source).value(), "");
  const auto check = [](std::string_view css, std::string_view expected) {
    const auto spec = parse_grid_template(css).value();
    auto box = grid().grid_template(spec).size(100, 60).build();
    expect_css(grid_test::grid_node(box).layout_grid({}).resolved_grid_css(spec).value(), expected);
  };
  check("grid:10px / auto-flow dense 2em 40%", "10px / auto-flow dense 32px 40%");
  check("grid:auto-flow auto / 1fr", "none / 100px");
  check("grid:20px 1fr / repeat(auto-fit, 30px);gap:1px", "20px 39px / 0px 0px 0px");
  check("grid:none", "none");
}

void subgrid() {
  const auto source = parse_grid_template("grid:10px / subgrid [a] repeat(auto-fill, [b])").value();
  const auto parent = parse_grid_template("grid:10px / repeat(2, [outer] 40px)").value();
  auto tree = grid().grid_template(parent).child(grid().grid_template(source).col_span_full()).build();
  const auto layout = grid_test::grid_node(tree).layout_grid({});
  expect_css(layout.subgrids.at(0).resolved_template_css(source).value(), "10px / subgrid [a] [b] [b]");
  expect_css(layout.subgrids.at(0).resolved_grid_css(source).value(), "10px / subgrid [a] [b] [b]");
  auto standalone = grid().grid_template(source).build();
  const auto no_parent = grid_test::grid_node(standalone).layout_grid({});
  expect_css(no_parent.resolved_template_css(source).value(), "10px / none");
}
} // namespace

int main() {
  try {
    tracks();
    areas();
    implicit();
    subgrid();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
