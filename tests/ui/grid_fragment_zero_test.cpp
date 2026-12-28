#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using B = GridBreak;
using F = GridFragmentainer;

GridFragmentFlow pages(const AnyElement& root, GridFragmentContext context = {100}) {
  auto flow = layout_grid_fragment_flow(grid_test::grid_node(root), {}, context);
  if (!flow) throw std::runtime_error(flow.error().message);
  return std::move(*flow);
}

void terminal() {
  const auto root = grid().w(20).child(div().h(100)).child(div().h(0)).build();
  const auto flow = pages(root, {100, {}, F::column});
  const auto& s = flow.slices;
  if (flow.page_count != 1 || flow.content_extent != 100 || flow.overflow_extent != 100 ||
      s.size() != 2 || s[1].page_index || s[1].offset != 100 || s[1].clip.size.height)
    throw std::runtime_error("zero-size terminal item opened an extra column");
}

void empty() {
  const auto root = grid().grid_template(parse_grid_template("grid:100px 0px / 20px").value()).build();
  if (pages(root).page_count != 1)
    throw std::runtime_error("empty terminal track counted as a page break");
}

void chain() {
  for (auto rule : {B::automatic, B::page, B::right}) {
    const auto root = grid().grid_template(parse_grid_template("grid:60px 0px 0px 20px / 20px").value())
        .child(div()).child(div()).child(div()).child(div().grid_breaks({.before=rule})).build();
    const auto flow = pages(root, {100, 60.F});
    const auto& s = flow.slices;
    const auto last = rule == B::right ? 2U : 1U;
    if (flow.page_count != last + 1 || s.size() != 4 || s[1].page_index || s[2].page_index ||
        s[1].offset != 100 || s[2].offset != 100 || s[3].page_index != last || s[3].offset ||
        flow.content_extent != last * 100 - 20)
      throw std::runtime_error("zero tracks lost the first page edge before a following break");
  }
}

void forced() {
  for (bool twice : {false, true}) {
    const auto root = grid().grid_template(parse_grid_template("grid:100px 0px 0px / 20px").value())
        .child(div()).child(div().grid_breaks({.before=B::page, .after=twice ? B::page : B::automatic}))
        .child(div()).build();
    const auto flow = pages(root);
    const auto& s = flow.slices;
    if (flow.page_count != 2U + twice || s.size() != 3 || s[1].page_index != 1 || s[1].offset ||
        s[2].page_index != 1U + twice || s[2].offset)
      throw std::runtime_error("zero item crossed a forced break");
  }
}

void gutters() {
  for (int gap : {10, 11}) {
    const auto root = grid().grid_template(parse_grid_template("grid:90px 0px / 20px").value())
        .row_gap(gap).child(div()).child(div()).build();
    const auto flow = pages(root);
    const auto& s = flow.slices.at(1);
    if (s.page_index != (gap > 10) || s.offset != (gap > 10 ? 0 : 100) ||
        flow.page_count != 1U + (gap > 10))
      throw std::runtime_error("a gutter must fit before its zero-sized track can stay");
  }
}

void reversed() {
  const auto root = grid().grid_template(parse_grid_template("grid:20px / 100px 0px;direction:rtl").value())
      .child(div()).child(div()).build();
  const auto flow = pages(root, {100, {}, F::page, true});
  const auto& s = flow.slices.at(1);
  if (flow.page_count != 1 || s.page_index || s.offset != 100 || s.clip.origin.x || s.clip.size.width)
    throw std::runtime_error("RTL terminal item lost the source edge or advanced to the next page");
}

void spanning() {
  const auto root = grid().grid_template(parse_grid_template("grid:100px 0px 20px / 20px 20px").value())
      .child(div().row_start(2).row_span(2).col_start(1))
      .child(div().row_start(3).col_start(2).grid_breaks({.before=B::page})).build();
  const auto flow = pages(root);
  const auto& s = flow.slices;
  if (flow.page_count != 2 || s.size() != 3 || s[0].page_index || s[0].offset != 100 ||
      s[0].clip.size.height || !s[0].forced_after || s[1].page_index != 1 || s[1].offset ||
      s[1].clip.origin.y != 100 || s[1].clip.size.height != 20)
    throw std::runtime_error("spanning item did not distinguish both sides of a full page");
}

void nested() {
  for (bool forced : {false, true}) {
    const auto root = grid().grid_template(parse_grid_template("grid:100px 0px / 20px").value())
        .child(grid().row_start(2).grid_template(parse_grid_template("grid:0px / 20px").value())
            .grid_breaks({.before=forced ? B::page : B::automatic})).build();
    const auto flow = pages(root);
    const auto& s = flow.slices.at(0);
    if (flow.page_count != 1U + forced || s.page_index != (forced ? 1U : 0U) || s.offset != (forced ? 0 : 100))
      throw std::runtime_error("nested empty item lost the parent boundary");
  }
}

void initial_run() {
  const auto root = grid().grid_template(parse_grid_template("grid:0px 50px / 20px").value())
      .child(div()).child(div().grid_breaks({.before=B::avoid})).build();
  const auto flow = pages(root, {100, 30.F});
  if (flow.page_count != 2 || flow.slices.at(0).page_index != 1 || flow.slices.at(0).offset ||
      flow.slices.at(1).page_index != 1 || flow.slices.at(1).offset)
    throw std::runtime_error("initial zero track left its deferred avoid run");
}

void limit() {
  const auto root = grid().grid_template(parse_grid_template("grid:65536px 0px / 20px").value())
      .child(div().row_start(2)).build();
  const auto flow = pages(root, {1});
  if (flow.page_count != 65536 || flow.slices.at(0).page_index != 65535 || flow.slices.at(0).offset != 1)
    throw std::runtime_error("zero terminal fragment consumed the last page twice");
}
} // namespace

int main() {
  int failures = 0;
  for (auto check : {terminal, empty, chain, forced, gutters, reversed, spanning, nested, initial_run, limit}) {
    try { check(); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; ++failures; }
  }
  return failures;
}
