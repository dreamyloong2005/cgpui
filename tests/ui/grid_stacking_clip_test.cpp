#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// A clipping ancestor between the containing block and the absolute
// child has no effect on that child (CSS 2 §11.1.1). Establishing a
// relative containing block at that ancestor changes the outcome.
void clip(bool relative, bool nested) {
  auto leaf = div().absolute().z_index(3).left(0).top(0).size(30, 30).bg(rgb(0, 255, 0)).build();
  leaf->assign_id({1});
  auto item = div().size(10, 10).overflow_hidden();
  if (relative) item = std::move(item).relative();
  if (nested) leaf = div().child(std::move(leaf)).build();
  auto other = div().absolute().z_index(1).left(0).top(0).size(30, 30).bg(rgb(255, 0, 0)).build();
  other->assign_id({2});
  auto root = div().css_grid().size(30, 30)
      .child(std::move(item).child(std::move(leaf))).child(std::move(other)).build();
  (void)root->layout({});
  for (float d : {0.F, 50.F}) {
    if (d) root->offset_layout({d, d});
    PaintList paint;
    root->paint(paint);
    const auto commands = paint.commands();
    if (commands.size() != 2 || commands.back().solid_rect.color.g != 1 ||
        root->hit_test({d + 5, d + 5}).value != 1 ||
        root->hit_test({d + 20, d + 20}).value != (relative ? 2 : 1))
      throw std::runtime_error("promoted descendant paint or clip hit");
    const auto& r = commands.back().clip_rect;
    if (relative != r.has_value() || (r && (r->origin.x != d || r->origin.y != d ||
        r->size.width != 10 || r->size.height != 10)))
      throw std::runtime_error("wrong containing block clip");
  }
}

void levels() {
  const auto checked = [](int level) {
    return div().grid_placement(parse_grid_placement("grid-area:1/1;z-index:" +
        std::to_string(level)).value());
  };
  auto a = std::move(checked(0)).layer(5).bg(rgb(255, 0, 0)).build();
  auto b = std::move(checked(3)).bg(rgb(0, 255, 0)).build();
  auto c = std::move(checked(9)).z_index(-1).bg(rgb(0, 0, 255)).build();
  b->assign_id({4});
  auto root = div().css_grid().size(30, 30).child(std::move(a)).child(std::move(b))
      .child(std::move(c)).build();
  (void)root->layout({});
  PaintList list;
  root->paint(list);
  const auto paint = list.commands();
  if (paint.size() != 3 || paint[0].solid_rect.color.b != 1 || paint[1].solid_rect.color.r != 1 ||
      paint[2].solid_rect.color.g != 1 || root->hit_test({10,10}).value != 4)
    throw std::runtime_error("CSS stack level must distinguish zero, negative and positive");
}
} // namespace

int main() {
  try {
    levels();
    for (bool relative : {false, true})
      for (bool nested : {false, true}) clip(relative, nested);
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
