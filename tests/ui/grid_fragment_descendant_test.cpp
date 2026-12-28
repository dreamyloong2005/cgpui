#include "cgpui/ui/grid_fragment_paint.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void descend() {
  auto root = grid().relative().w(50).grid_template(parse_grid_template("grid:50px auto 50px / 50px").value())
      .child(div().bg(rgb(0,128,0))
          .child(div().absolute().bg(rgb(20,30,50))
              .grid_placement(parse_grid_placement("grid-row-start:2;inset:0").value()))
          .child(div().absolute().bg(rgb(0,128,0))
              .grid_placement(parse_grid_placement("grid-row-start:3;inset:0").value())))
      .child(div().child(div().h(20).grid_breaks({.inside=GridBreak::avoid}))
                  .child(div().h(50).grid_breaks({.inside=GridBreak::avoid}))).build();
  const auto& node = grid_test::grid_node(root);
  const auto flow = layout_grid_fragment_flow(node, {}, {100, {}, GridFragmentainer::column}).value();
  const auto& s = flow.slices;
  if (flow.page_count != 2 || flow.content_extent != 200 || flow.overflow_extent != 200 ||
      flow.continuous.content.size.height != 170 || s.size() != 6 || s[3].child_index ||
      s[3].descendants != std::vector<std::size_t>{0} || s[3].clip.origin.y != 50 ||
      s[3].offset != 50 || s[3].clip.size.height != 50 || s[4].page_index != 1 ||
      s[4].clip.origin.y != 100 || s[4].clip.size.height != 70 || s[5].clip.origin.y != 120 ||
      s[5].offset != 50 || s[5].descendants != std::vector<std::size_t>{1})
    throw std::runtime_error("static wrapper masked an absolute Grid descendant");
  const auto& fills = flow.background_fills;
  if (fills.size() != 2 || fills[1].slice_index != 4 || fills[1].page_index != 1 ||
      fills[1].offset != 70 || fills[1].extent != 30)
    throw std::runtime_error("stretched positioned background did not follow row growth");
  PaintList ink;
  paint_grid_fragment_slice(node, s[0], ink).value();
  if (ink.commands().size() != 1 || !ink.commands()[0].clip_rect)
    throw std::runtime_error("a positioned descendant was painted with its static parent");
  paint_grid_fragment_slice(node, s[3], ink).value();
  if (ink.commands().size() != 2 || ink.commands().back().clip_rect->origin.y != 50)
    throw std::runtime_error("positioned fragment not painted with its own clip");
  auto stale = s[3];
  stale.descendants[0] = 7;
  if (paint_grid_fragment_slice(node, stale, ink))
    throw std::runtime_error("invalid paint source was accepted");
  PaintList ordinary;
  node.children()[0]->paint(ordinary);
  if (ordinary.commands().size() != 3)
    throw std::runtime_error("fragment paint changed later paint traversals");
}
} // namespace

int main() {
  try { descend(); }
  catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
