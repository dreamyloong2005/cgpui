#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// An auto, centered 2:1 item with a 100px intrinsic contribution. The
// grid area is available space for fit-content, not an authored maximum.
void fit(bool block, std::string css, float room, float width, float height,
         float content = 20, bool vertical = false, bool auto_row = false) {
  const std::string mode = vertical ? "writing-mode:vertical-lr;" : "";
  auto p = parse_grid_placement(mode + "place-self:start center;aspect-ratio:" +
      (vertical ? "1/2;" : "2;") + (css == "typed zero" ? "" : css)).value();
  if (css == "typed zero") (vertical ? p.zeros.min_width : p.zeros.min_height) = true;
  auto item = block ? div().grid_placement(p).child(div().size(100, content)).build()
                    : grid().grid_template(parse_grid_template(mode + "grid:" +
                          std::to_string(int(content)) + "px / 100px").value())
                          .grid_placement(p).child(div()).build();
  auto root = grid().grid_template(parse_grid_template(mode + "grid:" +
      (auto_row ? "auto" : "60px") + " / " + std::to_string(int(room)) + "px").value())
      .child(std::move(item)).build();
  const float offset = (room - width) / 2;
  for (int i = 0; i < 2; ++i) {
    const auto result = grid_test::grid_node(root).layout_grid({});
    if (auto_row && result.rows.sizes.at(0) != height)
      throw std::runtime_error("wrong row contribution " + result.rows.resolved_css());
    grid_test::expect(root, 0, vertical ? Rect{{0, offset}, {height, width}}
                                       : Rect{{offset, 0}, {width, height}});
  }
}

void fixed_inline(bool nested, std::string css, float expected, bool scroll) {
  auto p = parse_grid_placement("aspect-ratio:2;place-self:start;" + css).value();
  if (scroll) p.scrollable_y = true;
  auto item = nested ? grid().grid_template(parse_grid_template("grid:90px / 10px").value())
                          .grid_placement(p).child(div()).build()
                     : div().grid_placement(p).child(div().size(10, 90)).build();
  auto root = grid().grid_template(parse_grid_template("grid:auto / 60px").value())
      .child(std::move(item)).build();
  for (int i = 0; i < 2; ++i) {
    auto layout = grid_test::grid_node(root).layout_grid({});
    if (layout.rows.sizes.at(0) != expected)
      throw std::runtime_error("fixed inline row " + layout.rows.resolved_css());
    grid_test::expect(root, 0, {{0, 0}, {60, expected}});
  }
}
} // namespace

int main() {
  int failed = 0;
  for (bool block : {false, true}) {
    const auto fixed = [&](std::string css, float height, bool scroll = false) {
      try { fixed_inline(!block, css, height, scroll); }
      catch (const std::exception& e) {
        std::cerr << (block ? "block " : "grid ") << css << ": " << e.what() << '\n';
        ++failed;
      }
    };
    for (const std::string axis : {"width:60px;", "width:100%;", "justify-self:stretch;"}) {
      fixed(axis, 90);
      fixed(axis + "max-height:50px", 50);
      fixed(axis + "min-height:0", 30);
      fixed(axis, 30, true);
      fixed(axis + "overflow:auto", 30);
      fixed(axis + "overflow:clip", 90);
    }
    auto check = [&](std::string css, float room, float width, float height, float content = 20,
                     bool vertical = false, bool auto_row = false) {
      try { fit(block, css, room, width, height, content, vertical, auto_row); }
      catch (const std::exception& e) {
        std::cerr << (block ? "block " : "grid ") << room << "/" << content << (vertical ? " vertical " : " ")
                  << css << ": " << e.what() << '\n';
        ++failed;
      }
    };
    for (bool vertical : {false, true}) {
      if (block && vertical) continue;
      for (float room : {0, 40, 120}) check("", room, 100, 50, 20, vertical);
      check("", 40, 100, 50, 20, vertical, true);
      check("max-inline-size:70px", 40, 70, 35, 20, vertical);
      check("max-block-size:30px", 40, 60, 30, 20, vertical);
      check("min-block-size:80px", 40, 160, 80, 20, vertical);
      check("block-size:30px;min-inline-size:0", 40, 60, 30, 20, vertical);
      check("align-self:stretch", 40, 120, 60, 20, vertical);
      check("", 40, 100, 90, 90, vertical);
      check("min-block-size:0", 40, 100, 50, 90, vertical);
      check("typed zero", 40, 100, 50, 90, vertical);
      check("max-block-size:40px", 40, 80, 40, 90, vertical);
    }
  }
  return failed != 0;
}
