#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// CSS Overflow §3.1: hidden clips descendants, not the box's own
// background or border. The clipped area includes the padding.
void check(bool nested, bool isolate, bool absolute) {
  auto probe = div().size(90, 90).bg(rgb(0, 255, 0));
  if (absolute) probe = std::move(probe).absolute().top(-10).left(-10).z_index(3);
  auto leaf = std::move(probe).build();
  leaf->assign_id({1});
  auto host = nested ? div().css_grid() : div();
  if (isolate) host = std::move(host).z_index(0);
  auto item = std::move(host).relative().overflow_hidden().m(2).p(1)
      .border_width({3, 4, 5, 6}).child(std::move(leaf)).build();
  item->assign_id({2});
  auto root = div().grid_template(parse_grid_template("grid:30px / 40px").value())
      .child(std::move(item)).build();
  (void)root->layout({});
  grid_test::expect(root, 0, {{0, 0}, {40, 30}});
  for (float d : {0.F, 21.F}) {
    if (d) root->offset_layout({d, d});
    PaintList paint;
    root->paint(paint);
    const auto ink = paint.commands();
    if (ink.empty() || ink.back().solid_rect.color.g != 1 || !ink.back().clip_rect)
      throw std::runtime_error("missing clipped descendant");
    // Border box x=2..38, y=2..28. Padding box x=8..34, y=5..23.
    const auto [p, size] = *ink.back().clip_rect;
    if (p.x != 8+d || p.y != 5+d || size.width != 26 || size.height != 18)
      throw std::runtime_error("expected 26x18 padding clip, got " + std::to_string(p.x) +
          "," + std::to_string(p.y) + " " + std::to_string(size.width) + "x" + std::to_string(size.height));
    if (root->hit_test({d+35, d+15}).value != 2 || root->hit_test({d+21, d+25}).value != 2 ||
        root->hit_test({d+21, d+15}).value != 1)
      throw std::runtime_error("the box itself must own hits on its border");
    if (absolute && (root->hit_test({d+7, d+10}).value != 2 ||
                     root->hit_test({d+8.5F, d+5.5F}).value != 1))
      throw std::runtime_error("padding area belongs to visible absolute content");
  }
}
} // namespace

int main() {
  try {
    for (bool nested : {false, true})
      for (bool isolate : {false, true})
        for (bool absolute : {true, false}) check(nested, isolate, absolute);
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
