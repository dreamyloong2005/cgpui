#include "cgpui/ui/grid_fragment_paint.hpp"
#include "grid_test_support.hpp"
#include "grid_wpt_clip.hpp"

#include <iostream>

namespace {
using namespace cgpui;
constexpr GridFragmentContext columns{100, {}, GridFragmentainer::column};

auto monolith() {
  const auto size = parse_grid_template("contain:size").value().containment;
  return div().h(410).flex_item({.containment=size}).bg(rgb(255,0,0));
}

void oversized() {
  auto tree = grid().w(20).grid_template(parse_grid_template("grid:130px 25px / 20px").value())
      .child(monolith()).child(div()).build();
  const auto& node = grid_test::grid_node(tree);
  const auto f = layout_grid_fragment_flow(node, {}, columns).value();
  if (f.slices.size() != 2 || f.page_count != 2 || f.slices[0].clip.size.height != 410 ||
      f.slices[1].page_index != 1 || f.slices[1].offset || f.slices[1].clip.origin.y != 130 ||
      f.content_extent != 125 || f.overflow_extent != 125)
    throw std::runtime_error("monolithic overflow generated empty columns");
  const auto p = layout_grid_fragment_flow(node, {}, {100}).value();
  if (p.slices.size() != 6 || p.page_count != 5 || p.slices[0].clip.size.height != 100 ||
      p.slices.back().offset != 30 || p.overflow_extent != 410)
    throw std::runtime_error("column policy affected paged output");
}

void peers() {
  for (bool span : {false,true}) {
    const auto tree = grid().grid_template(parse_grid_template("grid:130px 25px / 20px 20px").value())
        .child(monolith().col_start(1).row_start(1))
        .child(div().col_start(2).row_start(1).row_span(span ? 2 : 1))
        .child(div().col_start(1).row_start(2)).build();
    const auto f = layout_grid_fragment_flow(grid_test::grid_node(tree), {}, columns).value();
    if (f.content_extent != 155 || f.overflow_extent != 410 || f.slices[0].clip.size.height != 100 ||
        f.slices.back().page_index != 1 || f.slices.back().offset != 30)
      throw std::runtime_error("a monolithic item moved a parallel or spanning sibling");
  }
}

void cyclic() {
  const auto tree = div().css_grid().w(20)
      .child(div().min_h(80).bg(rgb(0,128,0)).child(div().w_pct(100).h_pct(250)))
      .child(div().h(10)).build();
  const auto& node = grid_test::grid_node(tree);
  for (float page : {100,60,100}) {
    const auto f = layout_grid_fragment_flow(node, {}, {page}).value();
    if (f.content_extent != 90 || f.overflow_extent != 200 || f.slices.back().offset != std::fmod(80.F,page))
      throw std::runtime_error("percentage overflow moved a sibling");
    float background = 0;
    for (const auto& slice : f.slices) {
      PaintList ink;
      if (!paint_grid_fragment_slice(node, slice, ink)) throw std::runtime_error("invalid percentage fragment");
      for (const auto& c : ink.commands()) background += grid_wpt::clipped_fill(c).size.height;
    }
    if (background != 80) throw std::runtime_error("overflow grew its percentage basis");
  }
}
} // namespace

int main() {
  try {
    oversized();
    peers();
    cyclic();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
