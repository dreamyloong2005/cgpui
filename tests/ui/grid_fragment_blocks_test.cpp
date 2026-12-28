#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using B = GridBreak;
using F = GridFragmentainer;

auto blocks(float tail, B before = B::column) {
  return div().child(div().h(30)).child(div().h(tail).grid_breaks({.before=before}));
}

void parallel() {
  const auto root = grid().grid_template(parse_grid_template("grid:auto auto / 25px 25px").value())
      .child(blocks(50)).child(div()).child(div().col_span(2).h(20)).build();
  const auto& node = grid_test::grid_node(root);
  const auto flow = layout_grid_fragment_flow(node, {}, {100, {}, F::column}).value();
  const auto& s = flow.slices;
  if (flow.continuous.rows.sizes != std::vector<float>{80,20} || flow.content_extent != 170 ||
      flow.page_count != 2 || s.size() != 4 || s[0].clip.size.height != 30 || !s[0].forced_after ||
      s[1].clip.origin.y != 30 || s[1].clip.size.height != 50 || s[1].page_index != 1 || s[1].offset ||
      s[2].clip.size.height != 80 || s[2].forced_after || s[3].page_index != 1 || s[3].offset != 50)
    throw std::runtime_error("internal column break did not grow only its item's flow to 150px");
  const auto& fills = flow.background_fills;
  if (fills.size() != 3 || fills[0].slice_index || fills[0].offset != 30 || fills[0].extent != 70 ||
      fills[1].slice_index != 2 || fills[1].offset != 80 || fills[1].extent != 20 ||
      fills[2].slice_index != 2 || fills[2].page_index != 1 || fills[2].offset || fills[2].extent != 50)
    throw std::runtime_error("missing item or stretched peer background across a break");
  const auto pages = layout_grid_fragment_flow(node, {}, {100}).value();
  if (pages.content_extent != 100 || pages.slices.size() != 3 || pages.page_count != 1 ||
      !pages.background_fills.empty())
    throw std::runtime_error("column-only break affected page flow");
}

void consecutive() {
  const auto root = grid().grid_template(parse_grid_template("grid-template-columns:25px").value())
      .child(blocks(50)).child(blocks(10)).child(div().h(190)).build();
  const auto flow = layout_grid_fragment_flow(grid_test::grid_node(root), {}, {100, {}, F::column}).value();
  const auto& s = flow.slices;
  if (s.size() != 6 || flow.page_count != 4 || flow.content_extent != 400 ||
      s[2].offset != 50 || s[3].page_index != 2 || s[4].offset != 10 || s[4].clip.size.height != 90 ||
      s[5].page_index != 3 || s[5].clip.size.height != 100)
    throw std::runtime_error("oversized auto row did not fill remaining column after two continuations");
}

void capped() {
  const auto root = grid().grid_template(parse_grid_template("grid:auto 10px / 25px").value())
      .child(div().max_h(90).child(blocks(50, B::right))).child(div()).build();
  const auto flow = layout_grid_fragment_flow(grid_test::grid_node(root), {}, {100, 90.F}).value();
  const auto& s = flow.slices;
  if (flow.content_extent != 100 || flow.overflow_extent != 240 || s.size() != 3 ||
      s[0].offset != 10 || !s[0].forced_after || s[1].page_index != 2 || s[2].page_index != 1)
    throw std::runtime_error("wrapped break, page side or block max-height was lost");
  const auto& fills = flow.background_fills;
  if (fills.size() != 1 || fills[0].page_index || fills[0].offset != 40 || fills[0].extent != 60)
    throw std::runtime_error("max-height or blank page should stop the extra background");
}

void nested() {
  const auto root = grid().grid_template(parse_grid_template("grid:auto 10px / 25px").value())
      .child(grid().grid_template(parse_grid_template("grid:auto / 25px").value())
          .child(div().child(div().h(30).grid_breaks({.after=B::column})).child(div().h(20))))
      .child(div()).build();
  const auto flow = layout_grid_fragment_flow(grid_test::grid_node(root), {}, {100, {}, F::column}).value();
  if (flow.slices.size() != 3 || flow.content_extent != 130 ||
      flow.slices[1].descendants != std::vector<std::size_t>{0} || flow.slices.back().offset != 20)
    throw std::runtime_error("internal break lost while traversing a nested Grid");
  if (layout_grid_fragment_flow(grid_test::grid_node(root), {}, {100}).value().page_count != 1)
    throw std::runtime_error("nested block kept its previous column context");
}

void limits() {
  const auto root = grid().grid_template(parse_grid_template("grid:auto / 25px 25px").value())
      .child(div().h(80)).child(blocks(50)).build();
  const auto flow = layout_grid_fragment_flow(grid_test::grid_node(root), {}, {100, {}, F::column}).value();
  if (flow.background_fills.size() != 1 || flow.background_fills[0].slice_index != 1)
    throw std::runtime_error("a fixed sibling's background grew with the automatic row");
  for (bool avoid : {true, false}) {
    const auto item = grid().grid_template(parse_grid_template("grid:auto / 25px").value())
        .child(div().h(160).grid_breaks({.inside=avoid ? B::avoid_page : B::avoid_column})).build();
    const auto pages = layout_grid_fragment_flow(grid_test::grid_node(item), {}, {100, 60.F}).value();
    if (pages.page_count != (avoid ? 3 : 2) || pages.slices[0].offset != (avoid ? 0 : 40) ||
        pages.slices[0].clip.size.height != (avoid ? 100 : 60))
      throw std::runtime_error("oversized block ignored host-specific break avoidance");
  }
}
} // namespace

int main() {
  int failures = 0;
  for (auto check : {parallel, consecutive, capped, nested, limits}) {
    try { check(); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; ++failures; }
  }
  return failures;
}
