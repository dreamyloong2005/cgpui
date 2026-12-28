#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using grid_test::grid_node;

void multiple_flows() {
  const auto child = [](int column, int cut) {
    return grid().grid_template(parse_grid_template("grid:repeat(3,20px) / 30px").value())
        .row_start(2).col_start(column)
        .child(div().row_start(cut).grid_breaks({.before=GridBreak::force}));
  };
  const auto root = grid().grid_template(parse_grid_template(
      "grid:10px auto 10px / 30px 30px;row-gap:5px").value())
      .child(child(1, 2)).child(child(2, 3))
      .child(div().row_start(3).col_start(1).grid_breaks({.before=GridBreak::column})).build();
  const auto out = layout_grid_fragment_flow(grid_node(root), {}, {100, 80}).value();
  const auto& s = out.slices;
  if (s.size() != 5 || s[0].offset != 35 || s[0].clip.origin.y != 15 || s[0].clip.size.height != 20 ||
      s[1].clip.origin.y != 35 || s[1].clip.size.height != 40 || s[1].offset != 0 ||
      s[2].offset != 35 || s[2].clip.size.height != 40 || s[3].clip.size.height != 20 ||
      s[4].page_index != 1 || s[4].offset != 45 || out.content_extent != 135)
    throw std::runtime_error("parallel costs were added instead of taking their maximum");
  const auto col = layout_grid_fragment_flow(grid_node(root), {}, {100, 80, GridFragmentainer::column}).value();
  if (col.slices.back().page_index != 2 || col.slices.back().offset || col.page_count != 3 ||
      col.content_extent != 190)
    throw std::runtime_error("outer forced break failed to follow nested continuations");
}

void row_axis_reversed() {
  const auto root = grid().grid_template(parse_grid_template(
      "grid:40px / 30px 30px;writing-mode:vertical-rl").value())
      .child(grid().grid_template(parse_grid_template(
          "grid:10px 30px / subgrid;writing-mode:vertical-rl").value())
          .child(div().row_start(2).grid_breaks({.before=GridBreak::region})))
      .child(div().w(40)).build();
  const auto flow = layout_grid_fragment_flow(grid_node(root), {}, {60, 20, GridFragmentainer::region}).value();
  if (flow.continuous.subgrids.size() != 1 || flow.slices.size() != 3 || flow.page_count != 3 ||
      flow.slices[0].page_index != 1 || flow.slices[0].offset || flow.slices[0].clip.origin.x != 30 ||
      flow.slices[1].clip.origin.x != 0 || flow.slices[1].clip.size.width != 30 ||
      flow.slices[2].page_index != 1 || flow.slices[2].clip.size.width != 40)
    throw std::runtime_error("reversed or deferred item flow started at the wrong physical edge");
}

void zero_final_track() {
  const auto root = grid().grid_template(parse_grid_template("grid:20px / 40px").value())
      .child(grid().grid_template(parse_grid_template("grid:20px 0px / 40px").value())
          .child(div().row_start(2).grid_breaks({.before=GridBreak::force}))).build();
  const auto flow = layout_grid_fragment_flow(grid_node(root), {}, {60}).value();
  if (flow.page_count != 2 || flow.slices.size() != 2 || flow.slices.back().page_index != 1 ||
      flow.slices.back().clip.size.height)
    throw std::runtime_error("zero-sized continuation lost its own fragmentainer");
}

void projected() {
  const auto outer = [](auto child) {
    return grid().grid_template(parse_grid_template("grid:20px 20px / 20px 20px;row-gap:5px").value())
        .child(std::move(child).row_span(2).col_start(1))
        .child(div().row_start(2).col_start(2).grid_breaks({.before=GridBreak::page})).build();
  };
  const auto align = outer(grid().grid_template(parse_grid_template(
      "grid:10px 6px 25px / 20px;row-gap:2px").value()));
  const auto aligned = layout_grid_fragment_flow(grid_node(align), {}, {100}).value();
  const auto& parts = aligned.slices;
  if (parts.size() != 3 || parts[0].clip.size.height != 18 || parts[1].clip.origin.y != 20 ||
      parts[1].clip.size.height != 25 || aligned.overflow_extent != 125)
    throw std::runtime_error("parent gap replaced the child's discarded gutter");
  const auto earlier = outer(grid().grid_template(parse_grid_template(
      "grid:10px 6px 25px / 20px;row-gap:2px").value())
      .child(div().row_start(2).grid_breaks({.before=GridBreak::page})));
  const auto forced = layout_grid_fragment_flow(grid_node(earlier), {}, {100}).value();
  if (forced.page_count != 2 || forced.slices.size() != 3 || forced.slices[0].clip.size.height != 10 ||
      forced.slices[1].clip.origin.y != 12 || forced.overflow_extent != 133)
    throw std::runtime_error("an earlier inner forced break was duplicated by the parent");
  const auto defer = outer(grid().grid_template(parse_grid_template("grid:45px / 20px").value()));
  const auto shifted = layout_grid_fragment_flow(grid_node(defer), {}, {100}).value();
  if (shifted.slices.size() != 2 || shifted.slices.front().page_index != 1 ||
      shifted.slices.front().clip.size.height != 45 || shifted.overflow_extent != 145)
    throw std::runtime_error("indivisible first track was sliced by the parent");
  const auto repeated = grid().grid_template(parse_grid_template("grid:repeat(3,20px) / 20px 20px").value())
      .child(grid().grid_template(parse_grid_template("grid:12px 18px 30px / 20px").value())
          .row_span(3).col_start(1))
      .child(div().row_start(2).col_start(2).grid_breaks({.before=GridBreak::page}))
      .child(div().row_start(3).col_start(2).grid_breaks({.before=GridBreak::page})).build();
  const auto multi = layout_grid_fragment_flow(grid_node(repeated), {}, {100}).value();
  if (multi.page_count != 3 || multi.slices.size() != 5 || multi.slices[1].clip.size.height != 12 ||
      multi.slices[2].clip.size.height != 18 || multi.slices[3].clip.origin.y != 30 ||
      multi.slices[3].page_index != 2 || multi.overflow_extent != 230)
    throw std::runtime_error("multiple parent cuts failed to account for child progress");
}
} // namespace

int main() {
  int failures = 0;
  for (auto check : {multiple_flows, row_axis_reversed, zero_final_track, projected}) {
    try {
      check();
    } catch (const std::exception& e) {
      std::cerr << e.what() << '\n';
      ++failures;
    }
  }
  return failures;
}
