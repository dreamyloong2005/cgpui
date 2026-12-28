#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using grid_test::grid_node;

GridFragmentFlow pages(const AnyElement& root, GridFragmentContext context) {
  auto result = layout_grid_fragment_flow(grid_node(root), {}, context);
  if (!result) throw std::runtime_error(result.error().message);
  return std::move(*result);
}

void gutters() {
  const auto root = grid().grid_template(parse_grid_template(
      "grid:10px 20px 30px 10px / 20px 20px;row-gap:5px").value())
      .child(div().row_start(2).row_span(2).col_start(1))
      .child(div().row_start(3).col_start(2).grid_breaks({.before=GridBreak::column}))
      .child(div().row_start(4)).build();
  const auto whole = pages(root, {100});
  if (whole.slices.size() != 3 || whole.slices.front().clip.size.height != 55 ||
      whole.slices.front().offset != 15 || whole.content_extent != 85)
    throw std::runtime_error("uncut span lost its internal gutter");
  for (bool forced : {false, true}) {
    const auto flow = forced ? pages(root, {100, {}, GridFragmentainer::column}) : pages(root, {100, 40});
    const auto& s = flow.slices;
    if (s.size() != 4 || s[0].child_index || s[0].clip.origin.y != 15 || s[0].clip.size.height != 20 ||
        s[0].offset != (forced ? 15 : 75) || s[0].forced_after != forced || s[1].child_index ||
        s[1].page_index != 1 || s[1].clip.origin.y != 40 || s[1].clip.size.height != 30 || s[1].offset ||
        s[2].offset || s[3].offset != 35 || flow.content_extent != (forced ? 145 : 85))
      throw std::runtime_error("broken span incorrectly charged a gutter or skipped a partial page");
  }
}

void independent(bool fixed) {
  const auto root = grid().grid_template(parse_grid_template(fixed ?
      "grid:20px 20px 10px / 20px 20px" : "grid:auto auto 10px / 20px 20px").value())
      .child(grid().grid_template(parse_grid_template("grid:15px 25px / 20px").value())
          .row_start(1).row_span(2).col_start(1)
          .child(div().row_start(2).grid_breaks({.before=GridBreak::page})))
      .child(div().row_start(1).col_start(2).h(20))
      .child(div().row_start(2).col_start(2).h(20))
      .child(div().row_start(3).h(10)).build();
  const auto flow = pages(root, {100, 60});
  const auto& s = flow.slices;
  if (s.size() != 5 || s[0].child_index != 1 || s[0].offset != 40 || s[0].page_index ||
      s[1].child_index || !s[1].forced_after || s[1].offset != 40 || s[1].clip.size.height != 15 ||
      s[2].page_index != 1 || s[2].offset || s[2].clip.size.height != 25 ||
      s[3].page_index || s[3].offset != 60 || s[4].page_index != (fixed ? 0 : 1) ||
      s[4].offset != (fixed ? 80 : 25) || flow.content_extent != (fixed ? 50 : 95) ||
      flow.overflow_extent != (fixed ? 85 : 95))
    throw std::runtime_error("internal break synchronized sibling tracks or counted the span twice");
}

void reversed() {
  const auto root = grid().grid_template(parse_grid_template(
      "grid:20px / 15px 20px 30px;column-gap:4px;direction:rtl").value())
      .child(div().grid_placement(parse_grid_placement("grid-column:1 / span 3;right:3px").value())).build();
  const auto flow = pages(root, {30, 15, GridFragmentainer::page, true});
  const auto& s = flow.slices;
  if (s.size() != 3 || s[0].clip.origin.x != 55 || s[0].clip.size.width != 15 || s[0].offset != 18 ||
      s[1].clip.origin.x != 31 || s[1].offset != 3 || s[1].page_index != 1 ||
      s[2].clip.origin.x != -3 || s[2].page_index != 2 || s[2].offset != 3 || flow.content_extent != 75)
    throw std::runtime_error("reversed span clips did not follow their physical source");
}

void aligned() {
  const auto root = grid().grid_template(parse_grid_template(
      "grid:20px 30px / 20px 20px;row-gap:5px").value())
      .child(div().row_span(2).col_start(1).h(22))
      .child(div().row_span(2).col_start(2).h(10).align_self(GridAlign::end)).build();
  const auto flow = pages(root, {40, 20});
  const auto& s = flow.slices;
  if (s.size() != 3 || s[0].offset != 20 || s[0].clip.size.height != 20 ||
      s[1].page_index != 1 || s[1].clip.origin.y != 20 || s[1].clip.size.height != 2 ||
      s[2].page_index != 1 || s[2].offset != 20 || s[2].clip.origin.y != 45)
    throw std::runtime_error("discarding a gutter cropped fixed content or moved an aligned span");
}

void shared_cut() {
  const auto root = grid().grid_template(parse_grid_template("grid:20px 20px / 20px 20px;row-gap:5px").value())
      .child(grid().grid_template(parse_grid_template("grid:20px 20px / 20px;row-gap:5px").value())
          .row_span(2).col_start(1))
      .child(div().row_start(2).col_start(2).grid_breaks({.before=GridBreak::page})).build();
  const auto s = pages(root, {100}).slices;
  if (s.size() != 3 || !s[0].forced_after || s[0].clip.size.height != 20 ||
      s[1].page_index != 1 || s[1].clip.origin.y != 25 || s[1].offset || s[2].offset)
    throw std::runtime_error("parent forced break lost on matching nested track line");
}
} // namespace

int main() {
  try {
    gutters();
    independent(false);
    independent(true);
    reversed();
    aligned();
    shared_cut();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
