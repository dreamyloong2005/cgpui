#include "grid_test_support.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// Distinct first and last baselines from the start edge; the distance
// from the end to the last baseline depends on the used block size.
class Lines final : public StyledElement, public GridIntrinsicMeasurement {
 public:
  explicit Lines(std::string css) : StyledElement(Style{}) {
    set_grid_placement(parse_grid_placement(css).value());
  }
  float grid_min_content_width(DpiScale) const override { return 10; }
  std::optional<float> grid_baseline(Size, DpiScale, bool last, bool width) const override {
    if (width) return {};
    return last ? 16 : 6;
  }
};

void natural(std::string track, bool cyclic) {
  auto root = grid().grid_template(parse_grid_template(
      "grid:" + track + " / 50px 50px;align-items:last baseline").value())
      .child(std::make_unique<Lines>("height:50%")).child(std::make_unique<Lines>("height:20px")).build();
  for (float height : {80, 100, 90}) {
    (void)root->layout({.constraints = {{100, height}, {100, height}}});
    grid_test::expect(root, 0, {{0, height/2}, {50, height/2}});
    grid_test::expect(root, 1, {{50, cyclic ? height-20 : height/2}, {50, 20}});
  }
}

void inside_grid(std::string track, std::string distribution, float peer_y) {
  auto child = grid().grid_template(parse_grid_template("grid:10px / auto;align-content:" + distribution).value())
      .grid_placement(parse_grid_placement("height:50%").value()).child(div());
  auto root = grid().grid_template(parse_grid_template(
      "grid:" + track + " / 50px 50px;align-items:last baseline").value()).h(100)
      .child(std::move(child)).child(div().h(20)).build();
  for (int i = 0; i < 2; ++i) {
    const auto& box = grid_test::grid_node(root);
    (void)box.layout_grid({});
    grid_test::expect(root, 0, {{0, 50}, {50, 50}});
    grid_test::expect(box.children().front(), 0, {{0, peer_y + 10}, {50, 10}});
    grid_test::expect(root, 1, {{50, peer_y}, {50, 20}});
    if (box.block_baseline(true) != peer_y + 20) throw std::runtime_error("stale Grid baseline export");
  }
}

void first(std::string track, float peer_y) {
  auto child = grid().grid_template(parse_grid_template("grid:10px / auto;align-content:end").value())
      .grid_placement(parse_grid_placement("height:50%").value()).child(div());
  auto root = grid().grid_template(parse_grid_template(
      "grid:" + track + " / 50px 50px;align-items:baseline").value()).h(100)
      .child(std::move(child)).child(div().h(20)).build();
  (void)root->layout({});
  grid_test::expect(root, 0, {{0, 0}, {50, 50}});
  grid_test::expect(root, 1, {{50, peer_y}, {50, 20}});
}

void projected() {
  auto root = grid().grid_template(parse_grid_template(
      "grid:minmax(0,1fr) / 50px 50px;align-items:last baseline").value()).h(120)
      .child(grid().css_grid().subgrid_rows().pt(10).pb(20).align_items(GridAlign::last_baseline)
          .child(std::make_unique<Lines>("height:50%")))
      .child(std::make_unique<Lines>("height:20px")).build();
  (void)root->layout({});
  // Nested content box is 90px high. The end-aligned 45px box has
  // its last baseline at 120 - 20 - 45 + 16 = 71 in the parent.
  grid_test::expect(grid_test::grid_node(root).children().front(), 0, {{0, 55}, {50, 45}});
  grid_test::expect(root, 1, {{50, 55}, {50, 20}});
}
} // namespace

int main() {
  try {
    natural("minmax(10px,100px)", false);
    natural("minmax(0,1fr)", false);
    natural("auto", true);
    projected();
    first("100px", 30);
    first("auto", 0);
    for (auto tracks : {"100px", "minmax(10px,100px)", "minmax(0,1fr)"}) {
      inside_grid(tracks, "start", 40);
      inside_grid(tracks, "center", 60);
      inside_grid(tracks, "end", 80);
    }
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
