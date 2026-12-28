#include "grid_test_support.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using grid_test::grid_node;

void fit(bool block, std::string css, float left, float width, float room = 40, bool scrollable = false) {
  auto p = parse_grid_placement(css).value();
  p.scrollable_x = scrollable;
  auto item = block ? div().grid_placement(p).child(div().size(100, 20)).build()
                    : div().grid_template(parse_grid_template("grid:20px / 100px").value())
                        .grid_placement(p).child(div()).build();
  auto root = div().css_grid().grid_cols({GridTrack::px(room)}).child(std::move(item)).build();
  for (int i = 0; i < 2; ++i) {
    const auto snapshot = grid_node(root).layout_grid({});
    if (snapshot.columns.sizes.at(0) != room || snapshot.rows.sizes.at(0) != 20)
      throw std::runtime_error("item resized a fixed track: " + css);
    grid_test::expect(root, 0, {{left, 0}, {width, 20}});
    if (!block) grid_test::expect(grid_node(root).children()[0], 0, {{left, 0}, {100, 20}});
  }
}

class Words final : public StyledElement, public GridIntrinsicMeasurement {
 public:
  Words() : StyledElement(Style{}) {}
  mutable int calls = 0;
  float grid_min_content_width(DpiScale) const override { return 60; }
  LayoutOutput layout(LayoutInput input) const override {
    ++calls;
    auto size = constrain_size({160, 20}, input.constraints);
    size.height = size.width < 60 ? 80 : size.width < 160 ? 40 : 20;
    set_layout_bounds({.size=size});
    return {.size=size};
  }
};

void inline_grid(float room, std::string css, float width) {
  auto child = div().grid_template(parse_grid_template("display:inline-grid;grid:20px / 100px").value())
      .grid_placement(parse_grid_placement(css).value()).child(div());
  auto root = div().css_grid().grid_cols({GridTrack::px(room)}).child(std::move(child)).build();
  (void)root->layout({});
  grid_test::expect(root, 0, {{0, 0}, {width, 20}});
}

void vertical(bool orthogonal) {
  auto child = div().grid_template(parse_grid_template(
      "writing-mode:vertical-lr;grid:20px / 100px").value())
      .grid_placement(parse_grid_placement(orthogonal
          ? "writing-mode:vertical-lr;align-self:center"
          : "writing-mode:vertical-lr;justify-self:center").value()).child(div());
  auto root = div().grid_template(parse_grid_template(orthogonal
      ? "grid:40px / 20px" : "writing-mode:vertical-lr;grid:20px / 40px").value())
      .child(std::move(child)).build();
  (void)grid_node(root).layout_grid({});
  grid_test::expect(root, 0, {{0, -30}, {20, 100}});
}

void nested() {
  auto words = std::make_unique<Words>();
  const auto* leaf = words.get();
  AnyElement child = std::move(words);
  const auto placement = parse_grid_placement("justify-self:start").value();
  for (int i = 0; i < 8; ++i)
    child = div().css_grid().grid_placement(placement).child(std::move(child)).build();
  auto root = div().grid_template(parse_grid_template("grid:auto / 100%").value()).child(std::move(child)).build();
  for (float room : {20, 80, 200, 30}) {
    leaf->calls = 0;
    const auto r = grid_node(root).layout_grid({.constraints={.max_size={room, 200}}});
    const float width = std::clamp(room, 60.F, 160.F), height = width < 160 ? 40 : 20;
    grid_test::expect(root, 0, {{0, 0}, {width, height}});
    if (r.rows.sizes.at(0) != height || leaf->layout_bounds()->size.width != width)
      throw std::runtime_error("stale fit-content reflow");
    if (leaf->calls > 64)
      throw std::runtime_error("repeated fit-content probes: " + std::to_string(leaf->calls));
  }
}
} // namespace

int main() {
  try {
    for (bool block : {false, true}) {
      fit(block, "justify-self:start", 0, 100);
      fit(block, "justify-self:end", -60, 100);
      fit(block, "justify-self:center;min-width:0", -30, 100);
      fit(block, "justify-self:center;max-width:70px", -15, 70);
      fit(block, "justify-self:end;max-width:100%", 0, 40);
      fit(block, "justify-self:center;min-width:120px", -40, 120);
      fit(block, "justify-self:safe center", 0, 100);
      fit(block, "justify-self:start", 0, 100, 40, true);
      fit(block, "justify-self:start;width:50%", 0, 20);
      fit(block, "justify-self:start", 0, 100, 0);
      fit(block, "justify-self:center", 20, 100, 140);
      fit(block, "justify-self:stretch", 0, 40);
      fit(block, "justify-self:normal", 0, 40);
    }
    inline_grid(0, "justify-self:start", 100);
    inline_grid(40, "justify-self:start;max-width:70px", 70);
    inline_grid(40, "justify-self:start;max-width:100%", 40);
    inline_grid(40, "justify-self:start;min-width:100%", 100);
    inline_grid(40, "justify-self:normal", 40);
    vertical(true);
    vertical(false);
    nested();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
