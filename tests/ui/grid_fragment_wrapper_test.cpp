#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using B = GridBreak;
using F = GridFragmentainer;
using grid_test::grid_node;

void before() {
  auto tree = grid().child(div()).child(div().child(grid().child(div().grid_breaks({.before=B::column})))).build();
  const auto& node = grid_node(tree);
  if (node.layout_grid({}).break_points(F::column).at(1) != B::force)
    throw std::runtime_error("a plain block lost the first Grid row's column break");
  auto& block = dynamic_cast<StyledElement&>(*node.children()[1]);
  auto& inner = dynamic_cast<GridElement&>(*block.children()[0]);
  inner.children()[0]->set_grid_placement({});
  if (node.layout_grid({}).break_points(F::column).at(1) != B::automatic)
    throw std::runtime_error("stale wrapped Grid break after removing the declaration");
}

void edges() {
  // The middle wrapper has only one in-flow child. Both edges apply,
  // including a request from a non-leading member of the first row.
  auto inner = grid().grid_template(parse_grid_template("grid:20px / 10px 10px").value())
      .grid_breaks({.after=B::left}).child(div())
      .child(div().grid_breaks({.before=B::column, .after=B::right}));
  auto tree = grid().grid_template(parse_grid_template("grid:repeat(3,20px) / 20px").value())
      .child(div()).child(div().grid_breaks({.before=B::avoid})
          .child(div().absolute().grid_breaks({.before=B::page}))
          .child(div().child(std::move(inner)))
          .child(div().absolute().grid_breaks({.after=B::region}))).child(div()).build();
  const auto& node = grid_node(tree);
  const auto state = node.layout_grid({});
  if (state.break_points(F::column).at(1) != B::force || state.row_breaks.at(1) != B::avoid ||
      state.break_points(F::region).at(2) != B::automatic || grid_page_sides(state).at(2) != B::right ||
      state.break_points(F::column, true).front() != B::avoid || !state.subgrids.empty())
    throw std::runtime_error("wrapper mixed up Grid edges, side precedence, target, or axis");
  const auto columns = layout_grid_fragment_flow(node, {}, {100, {}, F::column}).value();
  const auto pages = layout_grid_fragment_flow(node, {}, {100}).value();
  if (columns.page_count != 2 || columns.slices.at(1).page_index != 1 || columns.slices[1].offset ||
      pages.page_count != 3 || pages.slices.at(1).page_index || pages.slices.at(2).page_index != 2)
    throw std::runtime_error("a wrapped Grid did not break its entire parent row");
}

void parallel() {
  auto tree = grid().grid_template(parse_grid_template("grid:auto / 20px 20px").value())
      .child(div().child(div().h(10))
          .child(grid().child(div().h(20).grid_breaks({.before=B::column, .after=B::column})))
          .child(div().h(30)))
      .child(div().h(60)).build();
  const auto flow = layout_grid_fragment_flow(grid_node(tree), {}, {100, {}, F::column}).value();
  const auto& s = flow.slices;
  if (flow.continuous.break_points(F::column) != std::vector(2, B::automatic) ||
      flow.page_count != 3 || flow.content_extent != 230 || s.size() != 4 ||
      s[0].clip.size.height != 10 || !s[0].forced_after || s[1].clip.size.height != 20 ||
      s[1].page_index != 1 || !s[1].forced_after || s[2].page_index != 2 ||
      s[2].clip.size.height != 30 || s[3].page_index || s[3].forced_after)
    throw std::runtime_error("an interior Grid edge must break only between block siblings");
}

void orthogonal() {
  for (bool contained : {false, true}) {
    const auto spec = parse_grid_template(std::string("grid:10px 10px / 10px 10px;writing-mode:vertical-lr") +
                                          (contained ? ";contain:layout" : "")).value();
    auto tree = grid().grid_template(parse_grid_template("grid:repeat(3,20px) / 20px").value())
        .child(div().row_start(2).child(grid().grid_template(spec)
            .child(div().col_start(1).row_start(2).grid_breaks({.before=B::page, .after=B::column})))).build();
    const auto state = grid_node(tree).layout_grid({});
    if (state.row_breaks.at(1) != (contained ? B::automatic : B::force) ||
        state.break_points(F::column).at(2) != B::automatic)
      throw std::runtime_error("wrapped orthogonal Grid ignored containment or exported an internal edge");
  }
}
} // namespace

int main() {
  int failures = 0;
  for (auto check : {before, edges, parallel, orthogonal}) {
    try { check(); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; ++failures; }
  }
  return failures;
}
