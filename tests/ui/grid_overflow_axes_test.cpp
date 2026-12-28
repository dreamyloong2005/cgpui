#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// The same computed pair controls clipping, hit testing and propagation
// to the outer Grid. Clipping an axis doesn't hide the other axis.
void child_clip(bool nested, std::string css, bool clip_x, bool clip_y, bool hidden = false) {
  auto leaf = div().size(60, 70).bg(rgb(0, 255, 0)).build();
  leaf->assign_id({1});
  auto host = nested ? div().grid_template(parse_grid_template("grid:70px / 60px;" + css).value())
                     : div().grid_placement(parse_grid_placement(css).value());
  if (hidden) host = std::move(host).overflow_hidden();
  auto root = grid().grid_template(parse_grid_template("grid:20px / 30px").value())
      .child(std::move(host).child(std::move(leaf))).build();
  const auto layout = grid_test::grid_node(root).layout_grid({});
  const auto size = layout.scroll_size;
  if (size.width != (clip_x ? 30 : 60) || size.height != (clip_y ? 20 : 70))
    throw std::runtime_error("propagated extent: " + css + " " + std::to_string(size.width) +
                             "x" + std::to_string(size.height));
  for (float d : {0.F, 25.F}) {
    if (d) root->offset_layout({d, d});
    PaintList list;
    root->paint(list);
    const auto commands = list.commands();
    if (commands.size() != 1) throw std::runtime_error("missing painted box");
    const auto clip = commands.front().clip_rect;
    for (float x : {10.F, 40.F})
      for (float y : {10.F, 40.F}) {
        const Point p{x + d, y + d};
        const bool visible = (!clip_x || x < 30) && (!clip_y || y < 20);
        if ((!clip || contains(*clip, p)) != visible || (root->hit_test(p).value == 1) != visible)
          throw std::runtime_error("clipping disagrees with hit test: " + css);
      }
  }
}

void container_clip(std::string css, bool clips) {
  auto leaf = div().size(70, 60).bg(rgb(0, 255, 0)).build();
  leaf->assign_id({1});
  auto root = grid().grid_template(parse_grid_template("grid:60px / 70px;" + css).value())
      .size(30, 20).child(std::move(leaf)).build();
  (void)root->layout({});
  if ((root->hit_test({40, 40}).value == 1) == clips)
    throw std::runtime_error("missing root clip: " + css);
}
} // namespace

int main() {
  try {
    for (bool nested : {false, true}) {
      child_clip(nested, "overflow:visible", false, false, true);
      child_clip(nested, "overflow:clip visible", true, false);
      child_clip(nested, "overflow:visible clip", false, true);
      child_clip(nested, "overflow:auto", true, true);
      child_clip(nested, "overflow-y:scroll", true, true);
      child_clip(nested, "overflow:clip hidden", true, true);
    }
    container_clip("overflow:visible", false);
    container_clip("overflow:clip", true);
    container_clip("overflow:visible hidden", true);
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
