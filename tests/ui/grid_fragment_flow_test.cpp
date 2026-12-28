#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using grid_test::grid_node;

void parallel(bool fixed, bool partial) {
  const auto root = grid().grid_template(parse_grid_template(
      fixed ? "grid:40px 10px / 20px 20px" : "grid:auto 10px / 20px 20px").value())
      .child(grid().grid_template(parse_grid_template("grid:20px 20px / 20px").value())
          .child(div().row_start(2).grid_breaks({.before=GridBreak::page})))
      .child(div().h(40))
      .child(div().h(10)).build();
  const auto& outer = grid_node(root);
  const auto continuous = outer.layout_grid({});
  if (continuous.fragments(100).value().size() != 1 || !continuous.subgrids.empty())
    throw std::runtime_error("inner forced break became a whole-grid cut");
  const float available = partial ? 60 : 100;
  const auto pages = layout_grid_fragment_flow(outer, {}, {100, available}).value();
  if (pages.page_count != 2 || pages.slices.size() != 4)
    throw std::runtime_error("missing nested continuation");
  auto& s = pages.slices;
  if (s[0].child_index != 0 || s[0].page_index || !s[0].forced_after || s[0].clip.size.height != 20 ||
      s[1].child_index != 0 || s[1].page_index != 1 || s[1].forced_after || s[1].offset ||
      s[1].clip.origin.y != 20 || s[1].clip.size.height != 20)
    throw std::runtime_error("source or destination clip does not reflect the child break");
  if (s[2].child_index != 1 || s[2].page_index || s[2].offset != 100 - available ||
      s[2].clip.size.height != 40 || s[2].forced_after || s[3].child_index != 2)
    throw std::runtime_error("parallel sibling was split, delayed or reordered");
  if (s[3].page_index != (fixed ? 0 : 1) || s[3].offset != (fixed ? 140 - available : 20) ||
      pages.content_extent != (fixed ? 50 : available + 30) || pages.overflow_extent != available + (fixed ? 20 : 30))
    throw std::runtime_error("auto row growth and fixed-size overflow were conflated");
  const auto columns = layout_grid_fragment_flow(outer, {}, {100, available, GridFragmentainer::column}).value();
  if (columns.slices.size() != 3 || columns.page_count != 1 || columns.content_extent != 50)
    throw std::runtime_error("page-only nested break escaped its target");
}

void orthogonal() {
  const auto root = grid().grid_template(parse_grid_template("grid:40px / 20px 20px").value())
      .child(grid().grid_template(parse_grid_template(
          "grid:20px / 16px 20px;writing-mode:vertical-lr;column-gap:4px").value())
          .child(div().col_start(2).grid_breaks({.before=GridBreak::column})))
      .child(div().h(40)).build();
  const auto out = layout_grid_fragment_flow(grid_node(root), {}, {80, {}, GridFragmentainer::column}).value();
  if (out.slices.size() != 3 || out.slices[0].clip.size.height != 16 || out.slices[1].clip.origin.y != 20 ||
      out.slices[1].clip.size.height != 20 || out.slices[2].clip.size.height != 40 ||
      out.overflow_extent != 100)
    throw std::runtime_error("orthogonal track axis or intervening gutter in item fragmentation");
}

void unsupported() {
  const auto root = grid().grid_template(parse_grid_template("grid:20px 20px / 20px").value())
      .child(div().row_span(2)).build();
  if (layout_grid_fragment_flow(grid_node(root), {}, {0}) ||
      layout_grid_fragment_flow(grid_node(root), {}, {-1}))
    throw std::runtime_error("unsupported fragment geometry returned a partial plan");
}

void crossing() {
  const auto root = grid().grid_template(parse_grid_template("grid:20px 20px / 20px 20px").value())
      .child(grid().grid_template(parse_grid_template("grid:15px 25px / 20px").value())
          .row_span(2).col_start(1))
      .child(div().row_start(2).col_start(2).grid_breaks({.before=GridBreak::page})).build();
  const auto& node = grid_node(root);
  const auto flow = layout_grid_fragment_flow(node, {}, {100, 60}).value();
  const auto& s = flow.slices;
  if (s.size() != 3 || s[0].clip.size.height != 15 || s[0].offset != 40 || !s[0].forced_after ||
      s[1].clip.origin.y != 15 || s[1].clip.size.height != 25 || s[1].page_index != 1 || s[1].offset ||
      s[2].page_index != 1 || flow.content_extent != 80 || flow.overflow_extent != 85 ||
      layout_grid_fragment_flow(node, {}, {100, {}, GridFragmentainer::column}).value().page_count != 1)
    throw std::runtime_error("non-aligned parent cut must respect inner tracks and host selection");
}
} // namespace

int main() {
  try {
    for (bool fixed : {false, true})
      for (bool partial : {false, true}) parallel(fixed, partial);
    orthogonal();
    crossing();
    unsupported();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
