#include "cgpui/ui/grid_fragment_flow.hpp"
#include "cgpui/ui/grid_page_sequence.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using B = GridBreak;
using F = GridFragmentainer;
using grid_test::grid_node;

void edges(std::string mode, bool contained, bool subgrid) {
  const auto spec = parse_grid_template(
      std::string(subgrid ? "grid:subgrid / subgrid" : "grid:20px / 20px") + ";contain:" + mode).value();
  auto root = grid().grid_template(parse_grid_template("grid:repeat(3,20px) / repeat(3,20px)").value())
      .child(grid().grid_template(spec).row_start(2).col_start(2)
          .child(div().grid_breaks({.before=B::page, .after=B::all}))).build();
  const auto state = grid_node(root).layout_grid({});
  const auto expected = contained ? B::automatic : B::force;
  for (bool columns : {false, true}) {
    const auto page = state.break_points(F::page, columns);
    if (page.at(1) != expected || page.at(2) != expected ||
        state.break_points(F::column, columns).at(1) != B::automatic ||
        state.break_points(F::region, columns).at(2) != expected ||
        state.fragments(100, 100, F::page, columns).value().size() != (contained ? 1 : 3))
      throw std::runtime_error("wrong descendant break propagation through contain:" + mode);
  }
}

void authored_edges() {
  // Containment does not suppress the container's own forced break or
  // turn a descendant's avoidance preference into a forced break.
  auto root = grid().grid_template(parse_grid_template("grid:repeat(3,20px) / 20px").value())
      .child(grid().grid_template(parse_grid_template("grid:20px / 20px;contain:layout").value())
          .row_start(2).grid_breaks({.before=B::column, .after=B::avoid_page})
          .child(div().grid_breaks({.before=B::avoid_region, .after=B::page}))).build();
  const auto state = grid_node(root).layout_grid({});
  if (state.break_points(F::column).at(1) != B::force ||
      state.break_points(F::region).at(1) != B::avoid ||
      state.break_points(F::page).at(2) != B::avoid)
    throw std::runtime_error("containment suppressed the wrong Grid breaks");
}

void host_edges() {
  auto root = grid().grid_template(parse_grid_template("grid:20px 20px / 20px 20px;contain:layout").value())
      .grid_breaks({.before=B::column, .after=B::avoid_page})
      .child(div().row_start(1).col_start(2).grid_breaks({.before=B::recto, .after=B::page})).build();
  const auto state = grid_node(root).layout_grid({});
  const auto columns = state.break_points(F::page, true);
  if (state.row_breaks.front() != B::automatic || state.row_breaks.at(1) != B::force ||
      columns.at(1) != B::force || columns.back() != B::avoid ||
      state.break_points(F::column).front() != B::force ||
      grid_page_sides(state).front() != B::automatic || grid_page_sides(state, true).at(1) != B::recto)
    throw std::runtime_error("host-facing rules lost an internal break or exposed a forced edge");
}

void parallel() {
  // The internal cut is still required inside the contained Grid. A
  // sibling sharing the outer row must fit on the original page.
  auto root = grid().grid_template(parse_grid_template("grid:40px / 20px 20px").value())
      .child(grid().grid_template(parse_grid_template("grid:20px 20px / 20px;contain:layout").value())
          .child(div().row_start(2).grid_breaks({.before=B::page})))
      .child(div().h(40)).build();
  const auto pages = layout_grid_fragment_flow(grid_node(root), {}, {100}).value();
  const auto& parts = pages.slices;
  if (pages.page_count != 2 || parts.size() != 3 || !parts[0].forced_after ||
      parts[0].clip.size.height != 20 || parts[1].page_index != 1 || parts[1].clip.origin.y != 20 ||
      parts[2].page_index != 0 || parts[2].clip.size.height != 40)
    throw std::runtime_error("containment suppressed internal fragmentation or broke a sibling");
}
} // namespace

int main() {
  try {
    for (bool subgrid : {false, true}) {
      for (auto mode : {"layout", "content", "strict"}) edges(mode, true, subgrid);
      for (auto mode : {"none", "paint", "style"}) edges(mode, false, subgrid);
    }
    authored_edges();
    host_edges();
    parallel();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
