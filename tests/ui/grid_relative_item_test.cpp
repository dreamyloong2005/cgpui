#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void check(const Element* leaf, float x, float y, float width, float height) {
  const auto r = leaf->layout_bounds().value();
  if (r.origin.x != x || r.origin.y != y || r.size.width != width || r.size.height != height)
    throw std::runtime_error("positioned item descendant: " + std::to_string(r.origin.x) + ", " +
        std::to_string(r.origin.y) + " " + std::to_string(r.size.width) + "x" +
        std::to_string(r.size.height));
}

void relayout() {
  const GridPlacement viewport{.external_containing_block = Rect{{-8, -8}, {800, 600}}};
  auto item = div().relative().p(4).grid_placement({.column = {.start = 2}})
      .child(div().absolute().w_pct(50).h_pct(100))
      .child(div().absolute().col_start(999).col_end(1000).w_pct(50).h_pct(50).right(3).bottom(4))
      .child(div().fixed().grid_placement(viewport).w_pct(25).h_pct(25))
      .child(div().fixed().grid_placement(viewport).size(12, 24).left(7).top(11)).build();
  const auto& leaves = dynamic_cast<StyledElement&>(*item).children();
  auto root = div().css_grid().grid_cols(2).grid_rows({GridTrack::px(60)}).p(5)
      .child(std::move(item)).build();
  for (float w : {90.f, 150.f}) {
    const float outer = 2 * w + 10;
    const auto grid = grid_test::grid_node(root).layout_grid(
        {.constraints = {.min_size = {outer, 0}, .max_size = {outer, 500}}});
    if (grid.columns.sizes.size() != 2 || grid.rows.sizes.size() != 1)
      throw std::runtime_error("relative item descendant created tracks");
    grid_test::expect(root, 0, {{w + 5, 5}, {w, 60}});
    check(leaves[0].get(), w + 9, 9, w / 2, 60);
    check(leaves[1].get(), w + 5 + w / 2 - 3, 31, w / 2, 30);
    check(leaves[2].get(), w + 9, 9, 200, 150);
    check(leaves[3].get(), -1, 3, 12, 24);
    root->offset_layout({4, 9});
    check(leaves[0].get(), w + 13, 18, w / 2, 60);
  }
}

void static_wrappers() {
  auto first = div().absolute().w_pct(150).h_pct(50).build();
  const auto* nested = first.get();
  auto second = div().absolute().left(0).top(0).w_pct(100).h_pct(100).build();
  const auto* inset = second.get();
  auto root = div().css_grid().grid_cols({GridTrack::px(30), GridTrack::px(80)})
      .grid_rows({GridTrack::px(50)})
      .child(div().col_start(2).relative().left(5).top(3)
          .child(div().size(10, 7))
          .child(div().child(div().child(std::move(first)).child(std::move(second))))).build();
  (void)root->layout({});
  check(nested, 35, 10, 120, 25);
  check(inset, 35, 3, 80, 50);
}

void explicit_position() {
  auto ordinary = div().z_index(0).build();
  auto relative = div().relative().grid_placement({.order = 3}).build();
  if (ordinary->grid_placement().relative_container ||
      !relative->grid_placement().relative_container || !relative->grid_placement().stack_level_zero)
    throw std::runtime_error("z-index and positioning are independent");
}
} // namespace

int main() {
  try {
    relayout();
    static_wrappers();
    explicit_position();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
