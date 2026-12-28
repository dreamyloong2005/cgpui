#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void container() {
  const auto root = grid().grid_template(parse_grid_template("grid:30px 30px / 30px").value())
      .grid_breaks({.before=GridBreak::avoid_page, .after=GridBreak::column, .inside=GridBreak::avoid_page})
      .child(div().row_start(1).grid_breaks({.before=GridBreak::page}))
      .child(div().row_start(2).grid_breaks({.after=GridBreak::avoid})).build();
  const auto layout = grid_test::grid_node(root).layout_grid({});
  const auto columns = layout.break_points(GridFragmentainer::column);
  const auto pages = layout.fragments(80, 40).value();
  const auto cols = layout.fragments(80, 40, GridFragmentainer::column).value();
  if (layout.row_breaks != std::vector{GridBreak::force, GridBreak::avoid, GridBreak::avoid} ||
      columns != std::vector{GridBreak::automatic, GridBreak::automatic, GridBreak::force} ||
      pages.size() != 2 || pages[0].clip.size.height != 0 || pages[1].clip.size.height != 60 ||
      cols.size() != 2 || cols[0].clip.size.height != 30 || cols[1].clip.size.height != 30)
    throw std::runtime_error("Grid container breaks not combined with row requests per context");
}

void class_c() {
  const auto root = grid().grid_template(parse_grid_template("grid:30px / 1fr;align-content:center").value())
      .h(70).grid_breaks({.avoid_inside=true}).build();
  const auto layout = grid_test::grid_node(root).layout_grid({});
  for (float room : {25, 55}) {
    const auto pages = layout.fragments(80, room).value();
    if (pages.size() != 2 || pages.front().clip.size.height || pages.back().clip.size.height != 70)
      throw std::runtime_error("class C cut through break-inside:avoid");
  }
}

void forced() {
  const auto root = grid().grid_template(parse_grid_template("grid:0px 20px 0px / 1fr;row-gap:3px").value())
      .grid_breaks({.inside=GridBreak::avoid})
      .child(div().row_start(2).grid_breaks({.before=GridBreak::force, .after=GridBreak::page})).build();
  const auto pages = grid_test::grid_node(root).layout_grid({}).fragments(100).value();
  if (pages.size() != 3 || !pages[0].forced_after || !pages[1].forced_after || pages[2].forced_after ||
      pages[0].clip.size.height || pages[1].block_offset != 3 || pages[1].clip.size.height != 20 ||
      pages[2].block_offset != 26 || pages[2].clip.size.height)
    throw std::runtime_error("lost a forced break at a zero-size track or charged its gutter");
}

void progress() {
  GridElement root(parse_grid_template("grid:2px / 1fr").value());
  const auto layout = root.layout_grid({});
  const auto pages = layout.fragments(0.0001F).value();
  const auto partial = layout.fragments(1, 0.25F).value();
  if (pages.size() != 2 || pages[0].clip.size.height != 1 || pages[1].block_offset != 1 ||
      partial.size() != 3 || partial.front().clip.size.height || partial[1].clip.size.height != 1)
    throw std::runtime_error("fragmentainer floor applied to first-page remaining space");
}
} // namespace

int main() {
  int failures = 0;
  for (auto check : {container, class_c, forced, progress}) {
    try {
      check();
    } catch (const std::exception& error) {
      ++failures;
      std::cerr << error.what() << '\n';
    }
  }
  return failures;
}
