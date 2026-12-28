#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

auto box(float height, float line) {
  return div().h(height).child(div().h(line).flex_item({.inline_block=true}));
}

void active_line() {
  auto root = grid().w(50).grid_template(parse_grid_template(
      "grid-template-columns:auto auto;align-items:baseline").value())
      .child(box(150,10)).child(box(200,60)).build();
  auto& node = dynamic_cast<GridElement&>(*root);
  for (float h : {60.F,40.F}) {
    if (h == 40) node.children()[1] = box(200,h).build();
    const auto f = layout_grid_fragment_flow(node, {}, {100, {}, GridFragmentainer::column}).value();
    if (node.block_baseline() != h || f.slices[0].offset != h-10 || f.slices[0].clip.size.height != 110-h ||
        f.slices[1].clip.origin.y != 100 || f.slices[1].clip.size.height != h+40)
      throw std::runtime_error("fragmented Grid aligned the boxes, not their atomic inline baselines");
  }
}

void edges() {
  auto root = grid().w(20).grid_template(parse_grid_template("align-items:start").value())
      .child(div().h(100).child(div().h(5))
          .child(div().h(10).m(2).flex_item({.inline_block=true}))
          .child(div().h(15).flex_item({.inline_block=true})).child(div().h(7))).build();
  const auto& node = grid_test::grid_node(root);
  (void)node.layout_grid({});
  if (node.block_baseline() != 19 || node.block_baseline(true) != 34)
    throw std::runtime_error("non-contributing siblings or inline margins displaced the line");
}
} // namespace

int main() {
  try { active_line(); edges(); }
  catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
