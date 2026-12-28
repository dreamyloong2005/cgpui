#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// CSS Break §5.5: move the fragments, not the break opportunity.
void offset(bool nested, float shift) {
  auto leaf = grid().grid_template(parse_grid_template("grid:15px 25px / 20px").value())
      .grid_placement(parse_grid_placement("align-self:start;top:" + std::to_string(shift) + "px").value())
      .child(div().row_start(2).grid_breaks({.before=GridBreak::page})).build();
  if (nested) {
    leaf = grid().grid_template(parse_grid_template("grid:50px / 20px").value())
        .grid_placement(parse_grid_placement("align-self:start;top:10%").value())
        .child(std::move(leaf)).build();
    shift += 5;
  }
  auto root = grid().grid_template(parse_grid_template("grid:50px 10px / 20px").value())
      .child(std::move(leaf)).child(div()).build();
  const auto& box = grid_test::grid_node(root);
  for (float remaining : {100, 60}) {
    const auto flow = layout_grid_fragment_flow(box, {}, {100, remaining});
    if (!flow) throw std::runtime_error(flow.error().message);
    const auto& s = flow->slices;
    if (s.size() != 3 || s[0].page_index || s[0].offset != 100 - remaining + shift ||
        s[1].page_index != 1 || s[1].offset != shift || s[2].page_index || s[2].offset != 150 - remaining ||
        s[0].clip.origin.y != shift || s[1].clip.origin.y != shift + 15 ||
        flow->content_extent != 60 || flow->overflow_extent != remaining + 25)
      throw std::runtime_error("relative movement changed the break or missed a continuation");
  }
}

void horizontal() {
  auto g = grid().grid_template(parse_grid_template("grid:20px / 40px 10px;direction:rtl").value())
      .child(grid().grid_template(parse_grid_template("grid:20px / 15px 25px;direction:rtl").value())
          .grid_placement(parse_grid_placement("right:4px;left:8px").value())
          .child(div().col_start(2).grid_breaks({.before=GridBreak::page})))
      .child(div()).build();
  const auto flow = layout_grid_fragment_flow(grid_test::grid_node(g), {},
      {100, {}, GridFragmentainer::page, true}).value();
  if (flow.slices[0].offset != 4 || flow.slices[1].offset != 4 || flow.slices[2].offset != 40)
    throw std::runtime_error("reversed fragment progression used the wrong offset edge");
}
} // namespace

int main() {
  try {
    for (bool nested : {false, true})
      for (float shift : {5, -8, 20}) offset(nested, shift);
    horizontal();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
