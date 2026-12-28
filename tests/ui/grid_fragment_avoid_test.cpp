#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using B = GridBreak;
using F = GridFragmentainer;

GridFragmentFlow columns(const AnyElement& root, float available = 100) {
  auto result = layout_grid_fragment_flow(grid_test::grid_node(root), {}, {100, available, F::column});
  if (!result) throw std::runtime_error(result.error().message);
  return std::move(*result);
}

auto inner(bool block, B cut) {
  auto body = block ? div() : grid().grid_template(parse_grid_template("grid:auto auto / 20px").value());
  return std::move(body).child(div().h(20)).child(div().h(40).grid_breaks({.before=cut}));
}

void prefix(bool block, B cut) {
  auto tree = grid().w(20).child(div().h(50))
      .child(inner(block, cut).grid_breaks({.before=B::avoid})).build();
  const auto flow = columns(tree);
  const auto& s = flow.slices;
  if (flow.page_count != 2 || flow.content_extent != 140 || s.size() != 3 ||
      s[0].page_index || s[1].page_index || s[1].offset != 50 || s[1].clip.size.height != 20 ||
      s[1].forced_after != (cut == B::column) || s[2].page_index != 1 || s[2].offset ||
      s[2].clip.size.height != 40 || flow.continuous.break_points(F::column).at(1) != B::avoid)
    throw std::runtime_error("discarded an avoid boundary despite a fitting internal break");
  // An earlier allowed boundary lets the entire first run move to the next column.
  const auto moved = columns(tree, 69);
  if (moved.slices[0].page_index != 1 || moved.slices[1].page_index != 1 ||
      moved.slices[2].page_index != 2 || moved.content_extent != 209)
    throw std::runtime_error("avoid run ignored the first child's required space");
}

void container() {
  auto tree = grid().w(20).grid_breaks({.inside=B::avoid_column})
      .child(div().h(10)).child(inner(false, B::column)).build();
  const auto flow = columns(tree, 30);
  if (flow.page_count != 2 || flow.content_extent != 70 || flow.slices.at(0).page_index ||
      flow.slices[1].offset != 80 || !flow.slices[1].forced_after || flow.slices[2].page_index != 1)
    throw std::runtime_error("a forced internal break must also terminate container avoidance");
}

void peers() {
  auto tree = grid().grid_template(parse_grid_template("grid:auto auto / 20px 20px").value())
      .child(div().h(30).col_span(2)).child(inner(false, B::column))
      .child(div().h(50).grid_breaks({.before=B::avoid, .inside=B::avoid})).build();
  for (float room : {79.F, 80.F}) {
    const auto flow = columns(tree, room);
    const auto& s = flow.slices;
    const auto first = room == 80 ? 0U : 1U;
    if (s.size() != 4 || s[0].page_index != first || s[1].page_index != first ||
        s[2].page_index != first + 1 || s[3].page_index != first || s[3].clip.size.height != 50)
      throw std::runtime_error("an internal cut ignored or forced its parallel peer");
  }
}
} // namespace

int main() {
  try {
    prefix(false, B::column);
    prefix(true, B::column);
    prefix(false, B::automatic);
    container();
    peers();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
