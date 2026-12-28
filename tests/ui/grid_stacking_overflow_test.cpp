#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// A stacking context is not necessarily an absolute containing block.
// Even inside z-index:2, overflow:hidden must clip in-flow content but
// not the absolute child positioned against the outer Grid (CSS2 §11.1.1).
void isolated(bool nested, bool relative, bool wrapper) {
  auto abs = div().absolute().left(0).top(0).size(40, 40).bg(rgb(0,255,0)).z_index(3).build();
  abs->assign_id({1});
  auto other = div().absolute().left(0).top(0).size(40, 40).bg(rgb(255,0,0)).z_index(1).build();
  other->assign_id({2});
  auto mid = nested ? div().css_grid() : div();
  if (relative) mid = std::move(mid).relative();
  if (wrapper) abs = div().child(std::move(abs)).build();
  auto box = std::move(mid).size(10, 10).z_index(2).overflow_hidden()
      .child(div().size(20, 20).bg(rgb(0,0,255))).child(std::move(abs)).build();
  if (nested) dynamic_cast<GridElement&>(*box).set_static_grid_item(!relative);
  auto root = div().css_grid().size(30, 30)
      .child(std::move(box)).child(std::move(other)).build();
  const auto layout = grid_test::grid_node(root).layout_grid({});
  PaintList paint;
  root->paint(paint);
  const auto commands = paint.commands();
  if (commands.size() != 3 || commands[0].solid_rect.color.r != 1 ||
      commands[1].solid_rect.color.b != 1 || !commands[1].clip_rect ||
      commands[1].clip_rect->size.width != 10 || commands[2].solid_rect.color.g != 1 ||
      commands[2].clip_rect.has_value() != relative ||
      root->hit_test({5, 5}).value != 1 || root->hit_test({20, 20}).value != (relative ? 2 : 1))
    throw std::runtime_error("isolated item conflates overflow and absolute CB: " +
        std::to_string(nested) + "/" + std::to_string(relative) + "/" + std::to_string(wrapper));
  // Both absolute boxes are 40px, so this outer scroll extent is
  // independent of which box is above the other.
  if (layout.scroll_size.width != 40 || layout.scroll_size.height != 40)
    throw std::runtime_error("direct absolute sibling missing from scroll area");
}

void scroll_area(bool nested, bool relative, bool wrapper) {
  auto abs = div().absolute().left(0).top(0).size(40, 40).build();
  if (wrapper) abs = div().child(std::move(abs)).build();
  auto mid = nested ? div().css_grid() : div();
  if (relative) mid = std::move(mid).relative();
  auto box = std::move(mid).size(10, 10).overflow_hidden().child(std::move(abs)).build();
  if (nested) dynamic_cast<GridElement&>(*box).set_static_grid_item(!relative);
  auto root = grid().css_grid().size(30, 30).child(std::move(box)).build();
  const auto size = grid_test::grid_node(root).layout_grid({}).scroll_size;
  if (size.width != (relative ? 30 : 40) || size.height != size.width)
    throw std::runtime_error("wrong absolute overflow extent: " + std::to_string(size.width));
}

// Skipping an intermediate static Grid's clip must not remove its
// enclosing positioning Grid's clip, even when both export paint order.
void exported() {
  auto abs = div().absolute().left(0).top(0).size(40, 40).bg(rgb(0,255,0)).z_index(3).build();
  abs->assign_id({1});
  auto inner = div().css_grid().size(10, 10).overflow_hidden().child(std::move(abs)).build();
  dynamic_cast<GridElement&>(*inner).set_static_grid_item(true);
  auto root = div().css_grid().size(40, 40)
      .child(div().css_grid().relative().size(30, 30).overflow_hidden().child(std::move(inner)))
      .build();
  (void)root->layout({});
  PaintList paint;
  root->paint(paint);
  const auto commands = paint.commands();
  if (commands.size() != 1 || !commands[0].clip_rect || commands[0].clip_rect->size.width != 30 ||
      root->hit_test({20,20}).value != 1 || root->hit_test({35,35}).value == 1)
    throw std::runtime_error("forwarded absolute child lost ancestor clip");
}
} // namespace

int main() {
  try {
    for (bool relative : {false, true}) {
      isolated(false, relative, false);
      isolated(false, relative, true);
      isolated(true, relative, false);
      scroll_area(false, relative, false);
      scroll_area(false, relative, true);
      scroll_area(true, relative, false);
    }
    exported();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
