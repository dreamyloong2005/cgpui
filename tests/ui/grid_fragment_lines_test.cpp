#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using B = GridBreak;

GridFragmentFlow columns(const AnyElement& tree, float height = 100) {
  auto flow = layout_grid_fragment_flow(grid_test::grid_node(tree), {}, {height, {}, GridFragmentainer::column});
  if (!flow) throw std::runtime_error(flow.error().message);
  return std::move(*flow);
}

auto stack(std::initializer_list<float> heights, bool lines = true) {
  auto item = div();
  for (float h : heights)
    item = std::move(item).child(div().size(50,h).flex_item({.inline_block=lines}));
  return item;
}

void intrinsic() {
  for (const auto* track : {"minmax(min-content,10px)", "auto", "1fr", "minmax(0,auto)", "minmax(0,1fr)"}) {
    auto tree = grid().grid_template(parse_grid_template(std::string("grid:") + track + " / 50px").value())
        .child(stack({50,100})).build();
    const auto flow = columns(tree);
    const auto& s = flow.slices;
    const auto& f = flow.background_fills;
    if (flow.content_extent != 200 || flow.continuous.rows.sizes[0] != 150 || s.size() != 2 ||
        s[0].clip.size.height != 50 || s[0].forced_after || s[1].page_index != 1 ||
        s[1].clip.origin.y != 50 || s[1].clip.size.height != 100 ||
        f.size() != 1 || f[0].offset != 50 || f[0].extent != 50 || f[0].page_index)
      throw std::runtime_error(std::string("lost a natural break, row growth or background: ") + track);
  }
}

void siblings() {
  for (bool lines : {true, false}) {
    auto tree = grid().w(50).child(stack({80,30}, lines)).child(div().h(70)).build();
    const auto flow = columns(tree);
    const auto& s = flow.slices;
    if (s.size() != 3 || s[0].clip.size.height != 80 || s[0].forced_after ||
        s[1].clip.size.height != 30 || s[2].page_index != 1 || s[2].offset != 30 ||
        flow.content_extent != 200 || flow.background_fills.at(0).extent != 20)
      throw std::runtime_error("the next row did not follow a natural continuation");
  }
}

void widows() {
  // Only lines have the initial widows/orphans constraints, not ordinary siblings.
  for (bool lines : {true, false}) {
    auto tree = grid().w(50).child(stack({20,20,20,20}, lines)).build();
    const auto flow = columns(tree, 60);
    if (flow.slices.size() != 2 || flow.slices[0].clip.size.height != (lines ? 40 : 60) ||
        flow.slices[1].clip.size.height != (lines ? 40 : 20) || flow.slices[0].forced_after)
      throw std::runtime_error("class B constraints were lost or applied at a class A boundary");
  }
}

void avoid() {
  auto root = grid().w(50).child(div().h(70))
      .child(stack({30,70}).grid_breaks({.before=B::avoid})).build();
  const auto flow = columns(root);
  if (flow.page_count != 2 || flow.content_extent != 170 || flow.slices.size() != 3 ||
      flow.slices[1].page_index || flow.slices[1].offset != 70 || flow.slices[1].forced_after)
    throw std::runtime_error("Rule 3 must relax before the avoided row break");
}
} // namespace

int main() {
  int failures = 0;
  for (auto check : {intrinsic, siblings, widows, avoid}) {
    try { check(); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; ++failures; }
  }
  return failures;
}
