#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

GridFragmentFlow pages(const AnyElement& root, GridFragmentContext context) {
  auto result = layout_grid_fragment_flow(grid_test::grid_node(root), {}, context);
  if (!result) throw std::runtime_error(result.error().message);
  return std::move(*result);
}

void resolved() {
  auto root = grid().grid_template(parse_grid_template(
      "grid:25% minmax(10px,1fr) 2fr / 20px").value()).h(120)
      .child(div()).child(div()).child(div()).build();
  const auto flow = pages(root, {60, 45});
  const auto& s = flow.slices;
  if (flow.continuous.rows.sizes != std::vector<float>{30,30,60} || s.size() != 3 ||
      s[0].offset != 15 || s[1].page_index != 1 || s[1].offset || s[2].page_index != 2 ||
      s[2].clip.origin.y != 60 || s[2].clip.size.height != 60 || flow.content_extent != 165)
    throw std::runtime_error("percentage or fractional tracks recomputed against a fragment");
}

void growth() {
  for (const auto* first : {"min-content", "max-content", "minmax(auto,60px)", "fit-content(60px)",
                            "1fr", "minmax(0px,1fr)", "minmax(40px,40px)"}) {
    auto root = grid().grid_template(parse_grid_template(std::string("grid:") + first + " 10px / 20px").value())
        .child(grid().grid_template(parse_grid_template("grid:15px 25px / 20px").value())
            .child(div().row_start(2).grid_breaks({.before=GridBreak::force})))
        .child(div()).build();
    const auto flow = pages(root, {100});
    const bool fixed = std::string_view(first) == "minmax(40px,40px)";
    // Maximizing to 60px stretches the child, leaving 20px after its last track.
    const int used = std::string_view(first) == "minmax(auto,60px)" ? 60 : 40;
    const int rest = used - 15;
    if (flow.continuous.rows.sizes[0] != used || flow.slices.size() != 3 ||
        flow.slices[1].page_index != 1 || flow.slices[1].offset || flow.slices[1].clip.size.height != rest ||
        flow.slices.back().page_index != (fixed ? 0 : 1) || flow.slices.back().offset != (fixed ? 40 : rest) ||
        flow.content_extent != (fixed ? 50 : 110 + rest) || flow.overflow_extent != (fixed ? 125 : 110 + rest))
      throw std::runtime_error(std::string("incorrect continuation growth: ") + first);
  }
}

void span() {
  auto root = grid().grid_template(parse_grid_template("grid:20px 20px / 20px").value())
      .child(div().row_span(2)).build();
  const auto flow = pages(root, {15});
  const auto& s = flow.slices;
  if (s.size() != 4 || s[0].clip.size.height != 15 || s[1].clip.size.height != 5 ||
      s[2].clip.origin.y != 20 || s[2].page_index != 2 || s[3].clip.size.height != 5 ||
      s[3].page_index != 3 || flow.content_extent != 50)
    throw std::runtime_error("oversized span skipped a partial track");
}

void oversized() {
  auto root = grid().grid_template(parse_grid_template(
      "grid:20px / 75px 15px;direction:rtl;column-gap:5px").value())
      .child(div()).child(div()).build();
  const auto flow = pages(root, {30, 10, GridFragmentainer::page, true});
  const auto& s = flow.slices;
  if (s.size() != 4 || s[0].page_index != 1 || s[0].clip.origin.x != 65 || s[0].clip.size.width != 30 ||
      s[1].page_index != 2 || s[1].clip.origin.x != 35 || s[2].page_index != 3 ||
      s[2].clip.origin.x != 20 || s[2].clip.size.width != 15 || s[3].page_index != 4 ||
      s[3].clip.origin.x || s[3].offset || flow.content_extent != 115)
    throw std::runtime_error("oversized reverse track crossed a page boundary or retained a broken gutter");
}

void zero() {
  auto root = grid().grid_template(parse_grid_template("grid:0px 20px 0px / 20px;row-gap:3px").value())
      .child(div()).child(div().grid_breaks({.before=GridBreak::force, .after=GridBreak::page}))
      .child(div()).build();
  const auto flow = pages(root, {100});
  const auto& s = flow.slices;
  if (s.size() != 3 || s[0].page_index || s[1].page_index != 1 || s[1].offset ||
      s[2].page_index != 2 || s[2].clip.origin.y != 26 || flow.page_count != 3 || flow.content_extent != 200)
    throw std::runtime_error("zero tracks lost distinct forced boundaries");
  auto empty = grid().grid_template(parse_grid_template("grid:20px 0px / 20px").value())
      .child(div().grid_breaks({.after=GridBreak::force})).build();
  if (pages(empty, {100}).page_count != 2)
    throw std::runtime_error("forced break into an empty track lost the last page");
}

void edges() {
  for (bool avoid : {false, true}) {
    auto root = grid().grid_template(parse_grid_template("grid:30px / 20px;align-content:center").value())
        .h(70).grid_breaks({.avoid_inside=avoid}).child(div()).build();
    const auto flow = pages(root, {80, 25});
    if (flow.slices.size() != 1 || flow.slices[0].page_index != 1 || flow.slices[0].clip.origin.y != 20 ||
        flow.slices[0].offset != (avoid ? 20 : 0) || flow.content_extent != (avoid ? 95 : 75))
      throw std::runtime_error("class C break misplaced aligned tracks or discarded end space");
  }
}
} // namespace

int main() {
  int failures = 0;
  for (auto check : {resolved, growth, oversized, span, zero, edges}) {
    try { check(); }
    catch (const std::exception& e) {
      std::cerr << e.what() << '\n';
      ++failures;
    }
  }
  return failures;
}
