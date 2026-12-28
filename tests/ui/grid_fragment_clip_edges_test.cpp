#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

GridFragmentFlow flow(const AnyElement& root) {
  auto result = layout_grid_fragment_flow(grid_test::grid_node(root), {}, {100});
  if (!result) throw std::runtime_error(result.error().message);
  return std::move(*result);
}

void negative_stack() {
  auto root = grid().size(20,200).grid_template(parse_grid_template("align-content:center").value())
      .child(div().h(300).child(div().h(150)).child(div().h(150))).build();
  const auto f = flow(root);
  const auto& s = f.slices;
  if (s.size() != 3 || s[0].offset != -50 || s[0].clip.size.height != 150 ||
      s[1].clip.origin.y != 100 || s[1].offset || s[2].clip.origin.y != 200)
    throw std::runtime_error("the first block run lost its negative alignment space");
}

void shifted() {
  auto root = grid().size(20,50).grid_template(parse_grid_template("grid:50px 50px / 20px;overflow:clip").value())
      .child(div()).child(div().grid_placement(parse_grid_placement("top:-20px").value())).build();
  const auto f = flow(root);
  if (f.page_count != 1 || f.slices.size() != 2 || f.slices[1].offset != 30 ||
      f.slices[1].clip.origin.y != 30 || f.slices[1].clip.size.height != 20)
    throw std::runtime_error("the destination clip ignored a relative shift");
}

void huge() {
  for (bool stack : {true, false}) {
    auto item = div().h(7000000);
    if (stack) item = std::move(item).child(div().h(30)).child(div().h(6999970));
    auto root = grid().w(20).grid_template(parse_grid_template("grid:50px / 20px;overflow:clip").value())
        .child(std::move(item)).build();
    const auto f = flow(root);
    if (f.content_extent != 50 || f.overflow_extent != 50 || f.page_count != 1 ||
        f.slices.size() != 1 || f.slices[0].clip.size.height != 50)
      throw std::runtime_error("invisible item overflow exhausted the fragment budget");
  }
}

void final_page() {
  for (auto first : {50,150}) {
    auto root = grid().size(20,first+30).grid_template(parse_grid_template(
        "grid:" + std::to_string(first) + "px 80px / 20px;overflow:clip").value())
        .child(div()).child(div()).build();
    const auto f = flow(root);
    const auto& s = f.slices.back();
    if (s.child_index != 1 || s.offset != 50 || s.clip.size.height != 30 ||
        s.page_index != first / 100 || f.page_count != s.page_index+1)
      throw std::runtime_error("a natural break discarded visible content on the final clipped page");
  }
}

void defer() {
  for (auto css : {"overflow:clip", "contain:size;overflow:clip"}) {
    auto root = grid().size(20,40).grid_template(parse_grid_template(css).value()).child(div().h(40)).build();
    const auto f = layout_grid_fragment_flow(grid_test::grid_node(root), {}, {100,20.F}).value();
    if (f.slices.size() != 1 || f.slices[0].offset || f.slices[0].page_index != 1 ||
        f.slices[0].clip.size.height != 40 || f.content_extent != 60 || f.overflow_extent != 60)
      throw std::runtime_error("deferring the entire Grid consumed part of its own clip");
  }
}

void empty() {
  auto root = grid().grid_template(parse_grid_template("grid:20px 20px / 20px 20px").value())
      .child(grid().size(20,40).grid_template(parse_grid_template("overflow:clip").value())
          .row_span(2).col_start(1))
      .child(div().row_start(2).col_start(2).grid_breaks({.before=GridBreak::page})).build();
  const auto f = flow(root);
  if (f.slices.size() != 2 || f.slices[0].page_index != 1 || f.slices[0].clip.size.height != 40)
    throw std::runtime_error("an empty clipped Grid lost its own paint source across a parent cut");
}
} // namespace

int main() {
  int failures = 0;
  for (auto check : {negative_stack, shifted, huge, final_page, defer, empty}) {
    try { check(); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; ++failures; }
  }
  return failures;
}
