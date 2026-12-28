#include "cgpui/ui/grid_fragment_paint.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void deep() {
  // Only the outer Grid establishes a containing block for the blue
  // child. The other absolute child has its own positioned parent.
  auto root = grid().relative().w(50)
      .grid_template(parse_grid_template("grid:40px [middle] 120px / 50px").value())
      .child(div().bg(rgb(0, 128, 0))
          .child(div().relative().h(10)
              .child(div().absolute().size(5, 5).top(0).bg(rgb(0, 90, 0))))
          .child(div().child(div()
              .child(div().h(5))
              .child(div().absolute().bg(rgb(0, 0, 200))
                  .grid_placement(parse_grid_placement("grid-row:middle / -1;inset:0").value())))))
      .build();
  const auto& node = grid_test::grid_node(root);
  const auto& outer = dynamic_cast<const StyledElement&>(*node.children()[0]);
  const auto& a = dynamic_cast<const StyledElement&>(*outer.children()[1]);
  const auto& b = dynamic_cast<const StyledElement&>(*a.children()[0]);
  for (float page : {100.F, 80.F, 100.F}) {
    const auto flow = layout_grid_fragment_flow(node, {}, {page, {}, GridFragmentainer::column}).value();
    const auto rect = b.children()[1]->layout_bounds().value();
    if (rect.origin.y != 40 || rect.size.height != 120)
      throw std::runtime_error("continuous descendant lost its Grid anchor");
    const auto& s = flow.slices;
    const std::vector<std::size_t> path{1, 0, 1};
    if (s.size() != 3 || !s[0].descendants.empty() || s[1].descendants != path ||
        s[2].descendants != path || s[1].page_index || s[1].offset != 40 ||
        s[1].clip.size.height != page - 40 || s[2].page_index != 1 || s[2].offset ||
        s[2].clip.origin.y != page || s[2].clip.size.height != 160 - page)
      throw std::runtime_error("missing or incorrectly split Grid descendant path");
    PaintList ink;
    paint_grid_fragment_slice(node, s.front(), ink).value();
    if (ink.commands().size() != 2)
      throw std::runtime_error("fragment must keep the local anchor and exclude the Grid anchor");
    for (std::size_t i : {1, 2}) {
      paint_grid_fragment_slice(node, s[i], ink).value();
      if (ink.commands().size() != i + 2 || ink.commands().back().clip_rect->origin.y != s[i].clip.origin.y)
        throw std::runtime_error("wrong nested fragment paint source");
    }
    PaintList plain;
    outer.paint(plain);
    if (plain.commands().size() != 3) throw std::runtime_error("fragment filter escaped its paint scope");
  }
}
} // namespace

int main() {
  try { deep(); }
  catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
