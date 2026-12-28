#include "cgpui/ui/grid_fragment_flow.hpp"
#include "cgpui/ui/grid_page_sequence.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using B = GridBreak;
using F = GridFragmentainer;
using grid_test::grid_node;

auto contained(std::string mode) {
  return grid().grid_template(parse_grid_template("grid:20px 20px / 20px 20px;gap:5px;" + mode).value())
      .child(div().row_start(2).col_start(2).grid_breaks({.before=B::all, .after=B::recto}));
}

void isolation(std::string mode, bool size) {
  auto item = contained(mode).build();
  const auto state = grid_node(item).layout_grid({});
  const auto edge = size || mode == "contain:layout" ? B::automatic : B::recto;
  for (bool columns : {false, true}) {
    const auto points = state.break_points(F::page, columns);
    if (points.at(1) != (size ? B::automatic : B::force) ||
        grid_page_sides(state, columns).at(2) != edge ||
        state.fragments(100, 100, F::column, columns).value().size() != (size ? 1 : 2))
      throw std::runtime_error("wrong internal size containment for " + mode);
  }
  const auto flow = layout_grid_fragment_flow(grid_node(item), {}, {100}).value();
  if (flow.page_count != (size ? 1 : 2) || flow.slices.at(0).offset != (size ? 25 : 0))
    throw std::runtime_error("internal break changed flow for " + mode);
}

void nested() {
  auto root = grid().grid_template(parse_grid_template("grid:45px 10px / 45px").value())
      .child(contained("contain:size").grid_breaks({.after=B::column}))
      .child(div().row_start(2)).build();
  const auto flow = layout_grid_fragment_flow(grid_node(root), {}, {100}).value();
  if (flow.continuous.break_points(F::page).at(1) != B::automatic ||
      flow.continuous.break_points(F::column).at(1) != B::force ||
      flow.page_count != 1 || flow.slices.size() != 2 || flow.slices.front().clip.size.height != 45 ||
      flow.slices.back().offset != 45)
    throw std::runtime_error("size containment must keep only the container's own breaks");
}

void graphical_slices() {
  // Try a fresh page before resorting to slicing an oversized monolith.
  auto root = contained("contain:size").build();
  const auto state = grid_node(root).layout_grid({});
  const auto moved = state.fragments(50, 30).value();
  const auto split = state.fragments(30).value();
  if (moved.size() != 2 || moved[0].clip.size.height != 0 || moved[1].clip.size.height != 45 ||
      split.size() != 2 || split[0].clip.size.height != 30 || split[0].forced_after ||
      split[1].clip.origin.y != 30 || split[1].clip.size.height != 15)
    throw std::runtime_error("monolithic slicing must preserve gutters and ignore track breaks");
  const auto deferred = layout_grid_fragment_flow(grid_node(root), {}, {50, 30.f}).value();
  const auto flow = layout_grid_fragment_flow(grid_node(root), {}, {30}).value();
  if (deferred.slices.at(0).page_index != 1 || deferred.slices.at(0).offset != 25 ||
      deferred.content_extent != 75 || flow.content_extent != 45 || flow.page_count != 2 ||
      flow.slices.size() != 2 || flow.slices[0].clip.size.height != 5 ||
      flow.slices[0].offset != 25 || flow.slices[1].clip.size.height != 15)
    throw std::runtime_error("monolithic flow must use continuous item positions");
}
} // namespace

int main() {
  try {
    for (auto mode : {"contain:size", "contain:strict", "container-type:size"}) isolation(mode, true);
    for (auto mode : {"contain:layout", "contain:inline-size", "container-type:inline-size"}) isolation(mode, false);
    nested();
    graphical_slices();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
