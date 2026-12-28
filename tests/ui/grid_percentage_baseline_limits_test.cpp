#include "grid_test_support.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <iostream>

namespace {
using namespace cgpui;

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

void first(std::string track, bool cyclic) {
  auto root = grid().grid_template(parse_grid_template(
      "grid:" + track + " / 50px 50px;align-items:baseline").value()).h(100)
      .child(std::make_unique<Lines>("height:50%")).child(div().h(20)).build();
  (void)root->layout({});
  // A constant first line is not enough: Grid §§11.3–4 test the item's size.
  grid_test::expect(root, 0, {{0, cyclic ? 0.f : 14.f}, {50, 50}});
  grid_test::expect(root, 1, {{50, 0}, {50, 20}});
}

void last(std::string track, std::string css, float height, float peer_y) {
  auto root = grid().grid_template(parse_grid_template(
      "grid:" + track + " / 50px 50px;align-items:last baseline").value()).h(100)
      .child(std::make_unique<Lines>(css)).child(std::make_unique<Lines>("height:20px")).build();
  (void)root->layout({});
  grid_test::expect(root, 0, {{0, 100 - height}, {50, height}});
  grid_test::expect(root, 1, {{50, peer_y}, {50, 20}});
}

void synthetic(std::string track, float shift) {
  auto root = grid().grid_template(parse_grid_template(
      "grid:" + track + " / 50px 50px;align-items:baseline").value()).h(100)
      .child(div().grid_placement(parse_grid_placement("min-height:50%").value()))
      .child(div().h(20)).build();
  (void)root->layout({});
  grid_test::expect(root, 0, {{0, 0}, {50, 50}});
  grid_test::expect(root, 1, {{50, shift}, {50, 20}});
}

void column(std::string track, float peer_x) {
  auto root = grid().grid_template(parse_grid_template(
      "grid:20px 20px / " + track + ";justify-items:last baseline").value()).w(100)
      .child(div().grid_placement(parse_grid_placement("width:10px;min-width:50%").value()))
      .child(div().w(20)).build();
  (void)root->layout({});
  grid_test::expect(root, 0, {{50, 0}, {50, 20}});
  grid_test::expect(root, 1, {{peer_x, 20}, {20, 20}});
}

void intrinsic(std::string limit, float row, float height, float shift) {
  auto root = grid().grid_template(parse_grid_template(
      "grid:auto / 50px 50px;align-items:baseline").value())
      .child(std::make_unique<Lines>("height:40px;" + limit)).child(div().h(20)).build();
  const auto result = grid_test::grid_node(root).layout_grid({});
  if (result.rows.sizes.at(0) != row)
    throw std::runtime_error("unexpected baseline shim for " + limit + ": " + result.rows.resolved_css());
  grid_test::expect(root, 0, {{0, shift}, {50, height}});
}
} // namespace

int main() {
  try {
    for (const std::string track : {"auto", "100px", "minmax(0,1fr)"}) {
      const bool cyclic = track == "auto";
      first(track, cyclic);
      last(track, "height:20px;min-height:50%", 50, cyclic ? 80 : 50);
      last(track, "height:80px;max-height:50%", 50, cyclic ? 80 : 50);
      last(track, "height:20px;min-height:calc(15px + 30%)", 45, cyclic ? 80 : 55);
      last(track, "height:80px;max-height:calc(80% - 20px)", 60, cyclic ? 80 : 40);
      synthetic(track, cyclic ? 0 : 30);
      column(track, cyclic ? 80 : 50);
    }
    // Inactive clamps leave the size independent of this auto track.
    last("auto", "height:40px;min-height:10%", 40, 60);
    last("auto", "height:40px;max-height:70%", 40, 60);
    // Grid §12.5 still adds the 20 - 6px shim to the intrinsic row.
    intrinsic("min-height:10%", 54, 40, 14);
    intrinsic("max-height:150%", 54, 40, 14);
    // A provisional shim would turn this active clamp into an inactive one.
    intrinsic("max-height:80%", 40, 32, 0);
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
