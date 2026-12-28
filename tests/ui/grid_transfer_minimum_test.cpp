#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// Grid §6.6 caps the input to a replaced item's transferred suggestion,
// not the actual image or its §12.5 intrinsic contributions.
void check(std::string tracks, std::string css, float expected, Size used = {120, 60},
           bool rows = false, Style style = {}, std::string subgrid = {}) {
  const ImageAssetDescriptor asset{.id = ImageAssetId{2}, .logical_size = {100, 50}};
  auto child = image(asset).style(style).build();
  child->set_grid_placement(parse_grid_placement(css).value());
  const auto& photo = *child;
  if (!subgrid.empty())
    child = grid().grid_template(parse_grid_template("grid:" + subgrid).value())
        .child(std::move(child)).build();
  auto root = grid().grid_template(parse_grid_template("grid:" + tracks).value())
      .size(10, 10).child(std::move(child)).build();
  const auto layout = grid_test::grid_node(root).layout_grid({});
  const auto& axis = rows ? layout.rows : layout.columns;
  const auto [w, h] = photo.layout_bounds().value().size;
  if (axis.sizes.at(0) != expected || w != used.width || h != used.height)
    throw std::runtime_error(tracks + "; " + css + ": " + axis.resolved_css() + " with " +
                             std::to_string(w) + "x" + std::to_string(h));
}

void transfer() {
  check("20px / auto", "height:60px", 40);
  check("auto / 40px", "width:120px", 20, {120, 60}, true);
  check("40px / auto;writing-mode:vertical-lr", "width:120px", 20);
  check("20px / 1fr", "height:60px", 40);
  check("20px / auto auto", "grid-column:1/3;height:60px", 20);
  check("200% / auto", "height:60px", 40);
  check("minmax(5px, 20px) / auto", "height:60px", 40);
  check("10px minmax(5px, 15px) / auto;row-gap:5px", "grid-row:1/3;height:60px", 60);
  check("auto / auto", "height:60px", 40, {120, 60}, false, {}, "20px / subgrid");

  // Remove the opposite-axis non-content edges before applying the
  // ratio, then restore this axis's edges: (20 - 5 - 2) * 2 + 7 + 3.
  const auto style = Style{}.with_padding({2, 3, 3, 4}).with_margin({1, 1, 1, 2});
  check("20px / auto", "height:60px", 36, {130, 67}, false, style);
  check("20px / auto", "height:60px;max-width:25px", 25, {25, 60});
  check("20px / auto", "height:60px;max-height:15px", 30, {30, 15});
  check("20px / auto", "height:60px;aspect-ratio:1", 20, {60, 60});
}

void inherited() {
  // §12.1: introspection is recursive. These rows all fit into a 10px
  // container, but a fitted row is not itself a fixed maximum.
  const auto row = [](std::string track, float expected) {
    check(track + " / auto", "height:60px", expected);
    check(track + " / auto", "height:60px", expected, {120, 60}, false, {}, "subgrid / subgrid");
  };
  row("10px", 20);
  row("200%", 40);
  row("minmax(0,1fr)", 120);
  row("minmax(5px,20px)", 40);
  row("minmax(5px,200%)", 40);
  row("minmax(0,max-content)", 120);
  // 1px parent gap vs. 3px subgrid gap. First track loses half the
  // difference, but a span over both tracks retains both maxima + 1.
  const auto parent = "repeat(2,minmax(0,8px)) / auto;row-gap:10%";
  const auto sub = "subgrid [a] [b] [c] / subgrid;row-gap:3px";
  check(parent, "grid-row:1/2;height:60px", 14, {120, 60}, false, {}, sub);
  check(parent, "grid-row:1/3;height:60px", 34, {120, 60}, false, {}, sub);
}

void controls() {
  check("20px / min-content", "height:60px", 120);
  check("20px / max-content", "height:60px", 120);
  check("20px / auto", "height:60px;min-width:0", 10);
  check("20px / 1fr 1fr", "grid-column:1/3;height:60px", 5);
  check("20px / auto", "height:60px;min-width:55px", 55);
  check("20px / auto", "height:60px", 10, {120, 60}, false, Style{}.with_overflow(Overflow::hidden));
  check("20px / auto", "height:60px;width:90px", 90, {90, 60});
  check("20px / auto", "height:auto", 100, {100, 50});
  check("auto / auto", "height:60px", 120);
  check("fit-content(20px) / auto", "height:60px", 120);
  check("20px auto / auto", "grid-row:1/3;height:60px", 120);
}
} // namespace

int main() {
  try {
    controls();
    transfer();
    inherited();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
