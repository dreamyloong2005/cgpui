#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using B = GridBreak;
using F = GridFragmentainer;

void unbroken() {
  auto root = grid().grid_template(parse_grid_template("grid:auto / 20px 20px").value())
      .child(div().child(div().h(20)).child(div().h(20).grid_breaks({.before=B::page})))
      .child(div().h(80)).build();
  const auto flow = layout_grid_fragment_flow(grid_test::grid_node(root), {}, {100, {}, F::column}).value();
  if (!flow.background_fills.empty() || flow.slices.at(0).clip.size.height != 80)
    throw std::runtime_error("an unbroken column must paint the full stretched box, not just its content");
}

void reverse() {
  auto root = grid().grid_template(parse_grid_template(
      "grid:20px / 40px;writing-mode:vertical-lr;direction:rtl").value())
      .child(div().grid_placement(parse_grid_placement("writing-mode:horizontal-tb").value())
          .child(div().h(20)).child(div().h(20))).build();
  for (float page : {100.F, 25.F}) {
    const auto flow = layout_grid_fragment_flow(grid_test::grid_node(root), {}, {page, {}, F::column, true});
    if (!flow) throw std::runtime_error(flow.error().message);
    const auto& s = flow->slices;
    if (s.size() != (page == 100 ? 1 : 2) || s.front().clip.origin.y + s.front().clip.size.height != 40 ||
        s.back().clip.origin.y || flow->content_extent != 40)
      throw std::runtime_error("opposite progression must preserve the continuous source");
  }
}

void empty_prefix() {
  for (bool nested : {false, true}) {
    auto item = nested ? grid().grid_template(parse_grid_template("grid:auto auto / 20px").value()) : div();
    auto root = grid().w(20).child(div().h(100))
        .child(std::move(item).grid_breaks({.before=B::avoid}).child(div().h(0))
            .child(div().h(20).grid_breaks({.before=B::column}))).build();
    const auto flow = layout_grid_fragment_flow(grid_test::grid_node(root), {}, {100, {}, F::column}).value();
    const auto& s = flow.slices;
    if (flow.page_count != 2 || flow.content_extent != 120 || s.size() != 3 ||
        s[1].page_index || s[1].offset != 100 || !s[1].forced_after || s[2].page_index != 1)
      throw std::runtime_error("internal break after a zero-sized first fragment advanced twice");
  }
}

void inline_edge() {
  auto root = grid().w(20).child(div().h(10))
      .child(div().child(div().size(20,20).flex_item({.inline_block=true}).grid_breaks({.before=B::column}))
                  .child(div().size(20,20).flex_item({.inline_block=true}))).build();
  if (grid_test::grid_node(root).layout_grid({}).break_points(F::column).at(1) != B::automatic)
    throw std::runtime_error("an atomic inline should not export block requests through its line");
}
} // namespace

int main() {
  int failures = 0;
  for (auto check : {unbroken, reverse, empty_prefix, inline_edge}) {
    try { check(); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; ++failures; }
  }
  return failures;
}
