#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// A positioned Grid isn't an item. Its inline size is fit-content if
// an inset is auto, and its own fixed tracks can overflow the grid area.
void nested(std::string mode) {
  const bool h = mode == "horizontal-tb";
  const bool reverse = mode == "vertical-rl";
  const auto writing = "writing-mode:" + mode + ";";
  const auto check = [&](std::string columns, std::string css, float start, float extent,
                         float padding = 0) {
    const auto tracks = parse_grid_template(writing + "grid:10px / " + columns).value();
    auto child = grid().grid_template(tracks).absolute().grid_placement(
        parse_grid_placement(writing + "grid-column:2/3;" + css).value()).child(div());
    auto root = grid().grid_template(parse_grid_template(
        writing + "display:inline-grid;grid:40px / 20px 80px").value()).child(std::move(child)).build();
    for (int i = 0; i < 2; ++i) {
      const auto result = grid_test::grid_node(root).layout_grid({});
      if (result.columns.sizes != std::vector<float>{20,80} || result.rows.sizes != std::vector<float>{40})
        throw std::runtime_error("positioned grid affected placement");
      const float x = reverse ? 30.F : 0.F;
      grid_test::expect(root, 0, h ? Rect{{start, 0}, {extent, 10}} : Rect{{x, start}, {10, extent}});
      if (padding) {
        const auto& inner = grid_test::grid_node(root).children().at(0);
        grid_test::expect(inner, 0, h ? Rect{{start + padding, 0}, {10, 10}}
                                     : Rect{{x, start + padding}, {10, 10}});
      }
    }
  };
  check("100px", "", 20, 100);
  check("10px", "inset-inline-end:10px", 80, 10);
  check("100px", "inset-inline-end:10px", -10, 100);
  check("10px", "inset-inline:10px;justify-self:center", 55, 10);
  check("10px", "inset-inline:10px", 30, 60);
  check("10px", "inset-inline-end:10px;inline-size:50%", 50, 40);
  check("100px", "max-inline-size:60px", 20, 60);
  check("10px", "min-inline-size:50px", 20, 50);
  check("10px", "padding-inline-start:10%", 20, 18, 8);
}

void automatic(bool vertical) {
  const std::string writing = vertical ? "writing-mode:vertical-lr;" : "";
  const auto child = [&](const char* sizes) {
    return div().absolute().grid_placement(parse_grid_placement(writing + "inset:10px;" + sizes).value());
  };
  auto root = grid().grid_template(parse_grid_template(writing + "grid:40px / 80px").value())
      .child(child("margin:auto"))
      .child(child("place-self:normal;margin:auto;max-inline-size:30px"))
      .child(child("place-self:center;margin:auto"))
      .child(child("aspect-ratio:1"))
      .child(child("aspect-ratio:1;block-size:20px")).build();
  (void)root->layout({});
  grid_test::expect(root, 0, {{10,10}, vertical ? Size{20,60} : Size{60,20}});
  grid_test::expect(root, 1, vertical ? Rect{{10,25},{20,30}} : Rect{{25,10},{30,20}});
  grid_test::expect(root, 2, {vertical ? Point{20,40} : Point{40,20}, {0,0}});
  grid_test::expect(root, 3, {{10,10},{60,60}});
  grid_test::expect(root, 4, {{10,10},{20,20}});
}
} // namespace

int main() {
  try {
    for (auto mode : {"vertical-lr", "vertical-rl", "horizontal-tb"}) nested(mode);
    for (bool vertical : {false, true}) automatic(vertical);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
