#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

GridFragmentFlow flow(const AnyElement& root, GridFragmentContext context = {100}) {
  auto result = layout_grid_fragment_flow(grid_test::grid_node(root), {}, context);
  if (!result) throw std::runtime_error(result.error().message);
  return std::move(*result);
}

void end() {
  for (bool clip : {true, false}) {
    auto root = grid().size(20,100).grid_template(parse_grid_template(clip ? "overflow:clip" : "").value())
        .child(div().h(110)).build();
    const auto f = flow(root);
    if (f.content_extent != 100 || f.overflow_extent != (clip ? 100 : 110) ||
        f.continuous.rows.sizes.at(0) != 110 || f.page_count != (clip ? 1 : 2) ||
        f.slices.size() != f.page_count || f.slices[0].clip.size.height != 100)
      throw std::runtime_error("fixed root and overflowing tracks were conflated");
  }
}

void start() {
  for (bool clip : {true, false}) {
    auto root = grid().size(20,200).grid_template(parse_grid_template(
        clip ? "align-content:center;overflow-y:clip" : "align-content:center").value())
        .child(div().h(300)).build();
    const auto f = flow(root);
    const auto& s = f.slices;
    if (f.continuous.rows.offsets.at(0) != -50 || f.content_extent != 200 ||
        f.overflow_extent != (clip ? 200 : 250) || f.page_count != (clip ? 2 : 3) ||
        s.size() != f.page_count || s[0].page_index || s[0].offset != (clip ? 0 : -50) ||
        s[0].clip.origin.y != s[0].offset || s[0].clip.size.height != (clip ? 100 : 150) ||
        s[1].clip.origin.y != 100 || s[1].offset || s[1].clip.size.height != 100)
      throw std::runtime_error("start overflow became a previous fragment");
  }
}

void reverse() {
  auto root = grid().size(100,25).grid_template(parse_grid_template(
      "grid:40px / 180px;direction:rtl;justify-content:center;overflow:clip").value())
      .child(div()).build();
  const auto f = flow(root, {60, {}, GridFragmentainer::page, true});
  const auto& s = f.slices;
  if (f.content_extent != 100 || f.overflow_extent != 100 || f.page_count != 2 || s.size() != 2 ||
      s[0].offset || s[0].clip.origin.x != 40 || s[0].clip.size.width != 60 ||
      s[1].clip.origin.x || s[1].clip.size.width != 40 || s[0].clip.size.height != 25)
    throw std::runtime_error("reversed logical offsets cropped the wrong physical edge");
}

void beyond() {
  // The item is registered on its terminal row, which is wholly clipped.
  auto root = grid().size(20,50).grid_template(parse_grid_template(
      "grid:60px 7000000px / 20px;overflow:clip").value())
      .child(div().row_start(1).col_start(1).row_span(2))
      .child(div().row_start(2).col_start(1).grid_breaks({.before=GridBreak::right})).build();
  const auto f = flow(root);
  if (f.page_count != 1 || f.slices.size() != 1 || f.slices[0].child_index ||
      f.slices[0].forced_after || f.slices[0].clip.size.height != 50 || f.overflow_extent != 50)
    throw std::runtime_error("clipped rows consumed pages or lost a crossing span");
}

void nested() {
  for (bool clip : {true, false}) {
    auto child = grid().size(20,60).grid_template(parse_grid_template(clip ? "overflow:clip" : "").value())
        .child(div().h(140));
    auto root = grid().w(20).child(std::move(child)).child(div().h(20)).build();
    const auto f = flow(root);
    if (f.content_extent != 80 || f.overflow_extent != (clip ? 80 : 140) ||
        f.slices.size() != (clip ? 2 : 3) || f.slices[0].descendants != std::vector<std::size_t>{0} ||
        f.slices[0].clip.size.height != (clip ? 60 : 100) || f.slices.back().offset != 60)
      throw std::runtime_error("nested overflow changed a sibling's start");
  }
}
} // namespace

int main() {
  int failures = 0;
  for (auto check : {end, start, reverse, beyond, nested}) {
    try { check(); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; ++failures; }
  }
  return failures;
}
