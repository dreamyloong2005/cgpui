#include "cgpui/ui/grid_fragment_paint.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void marker() {
  // At y=50 in the continuous Grid, the static position moves with
  // the second block. The absolute's 80px height does not grow the row.
  auto tree = div().css_grid().relative().w(30)
      .child(div().bg(rgb(0, 100, 0))
          .child(div().h(30))
          .child(div().h(20).grid_breaks({.before=GridBreak::column}))
          .child(div().absolute().size(30, 80).bg(rgb(100, 0, 0)))).build();
  const auto& node = grid_test::grid_node(tree);
  for (auto host : {GridFragmentainer::page, GridFragmentainer::column, GridFragmentainer::page}) {
    const auto f = layout_grid_fragment_flow(node, {}, {80, {}, host}).value();
    const bool cut = host == GridFragmentainer::column;
    const auto& s = f.slices;
    if (s.size() != (cut ? 4 : 3) || f.content_extent != (cut ? 100 : 50) ||
        f.overflow_extent != (cut ? 180 : 130) || f.page_count != (cut ? 3 : 2))
      throw std::runtime_error("wrapper clipped a child positioned at its static rectangle");
    const auto& a = s[s.size() - 2];
    const auto& b = s.back();
    if (a.descendants != std::vector<std::size_t>{2} || b.descendants != a.descendants ||
        a.page_index != cut || a.offset != (cut ? 20 : 50) || a.clip.origin.y != 50 ||
        a.clip.size.height != 80 - a.offset || b.page_index != a.page_index + 1 ||
        b.offset || b.clip.origin.y != 130 - a.offset || b.clip.size.height != a.offset)
      throw std::runtime_error("the hypothetical position did not follow the preceding block");
    PaintList ink;
    for (const auto& part : s) paint_grid_fragment_slice(node, part, ink).value();
    if (ink.commands().size() != s.size()) throw std::runtime_error("duplicate static descendant paint");
  }
}

void centered() {
  auto tree = grid().relative().w(30)
      .grid_template(parse_grid_template("grid:40px 40px / 30px;align-items:end").value())
      .child(div().h(40))
      .child(div().h(40).grid_breaks({.before=GridBreak::page})
          .child(div().h(20))
          .child(div().absolute().size(30, 10).align_self(GridAlign::center).row_start(1).row_end(2)))
      .build();
  const auto f = layout_grid_fragment_flow(grid_test::grid_node(tree), {}, {100}).value();
  const auto& s = f.slices.back();
  if (s.child_index != 1 || s.descendants != std::vector<std::size_t>{1} ||
      s.page_index != 1 || s.clip.origin.y != 55 || s.offset != 15 || s.clip.size.height != 10)
    throw std::runtime_error("auto insets used Grid alignment instead of the static block's rectangle");
}

void direction() {
  for (bool rtl : {false, true}) {
    auto spec = parse_grid_template("grid:20px / 40px 40px").value();
    spec.rtl = rtl;
    auto tree = grid().relative().grid_template(spec)
        .child(div())
        .child(div().grid_placement({.rtl=!rtl}).grid_breaks({.before=GridBreak::page})
            .child(div().absolute().size(10, 10))
            .child(div().absolute().size(10, 10).grid_placement(
                parse_grid_placement("left:0;right:0;grid-column:2/3;justify-self:self-start").value())))
        .build();
    const auto f = layout_grid_fragment_flow(
        grid_test::grid_node(tree), {}, {100, {}, GridFragmentainer::page, true}).value();
    if (f.slices.size() != 4) throw std::runtime_error("missing horizontal positioned slices");
    for (std::size_t i : {0, 1}) {
      const auto& s = f.slices.at(2 + i);
      if (s.descendants != std::vector<std::size_t>{i} || s.page_index != 1 ||
          s.clip.origin.x != (rtl ? 0 : 70) || s.offset != 30 || s.clip.size.width != 10)
        throw std::runtime_error("lost wrapper direction, subject " + std::to_string(i));
    }
  }
}
} // namespace

int main() {
  try { marker(); centered(); direction(); }
  catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
