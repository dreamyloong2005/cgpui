#include "grid_test_support.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <iostream>
#include <limits>

namespace {
using namespace cgpui;

// Physical height is shared even when the child numbers its lines in
// reverse. A track awaiting intrinsic sizing is not a zero-size track.
struct Observer final : StyledElement, GridIntrinsicMeasurement {
  explicit Observer(std::string line) : StyledElement(Style{}) {
    set_grid_placement(parse_grid_placement("writing-mode:vertical-rl;grid-column:" + line).value());
  }
  mutable std::optional<float> first;
  float grid_min_content_width(DpiScale) const override { return 15; }
  std::optional<float> grid_min_content_height(DpiScale) const override { return 20; }
  LayoutOutput layout(LayoutInput input) const override {
    const auto h = input.constraints.max_size.height;
    if (!first) first = h;
    const auto size = constrain_size({h < 30 ? 30.F : 15.F, 45}, input.constraints);
    set_layout_bounds({.size = size});
    return {.size = size};
  }
};

void inheritance(bool rtl) {
  auto known = std::make_unique<Observer>(rtl ? "2" : "1");
  auto pending = std::make_unique<Observer>(rtl ? "1" : "2");
  const auto *a = known.get(), *b = pending.get();
  const auto mode = std::string("writing-mode:vertical-rl;direction:") + (rtl ? "rtl" : "ltr");
  auto sub = grid().grid_template(parse_grid_template(mode + ";grid:max-content / subgrid").value())
      .grid_placement(parse_grid_placement(mode + ";grid-row:1/3").value())
      .child(std::move(known)).child(std::move(pending));
  auto root = grid().grid_template(parse_grid_template("grid:0px auto / max-content").value())
      .child(std::move(sub)).build();
  (void)grid_test::grid_node(root).layout_grid({});
  if (a->first != 0 || b->first != std::numeric_limits<float>::infinity())
    throw std::runtime_error("inheritance conflated zero and unknown row sizes");
}

void projected(std::string rows, float ratio_width) {
  auto leaf = div().build();
  auto& item = *leaf;
  auto middle = grid().grid_template(parse_grid_template("grid:" + rows + " / subgrid").value())
      .grid_placement(parse_grid_placement("align-self:start").value()).child(std::move(leaf));
  auto root = grid().grid_template(parse_grid_template("grid:auto / max-content").value())
      .child(std::move(middle)).build();
  const auto check = [&](std::string css, float expected) {
    item.set_grid_placement(parse_grid_placement(css).value());
    for (int i = 0; i < 2; ++i) {
      const auto layout = grid_test::grid_node(root).layout_grid({});
      if (layout.columns.sizes.at(0) != expected)
        throw std::runtime_error("subgrid " + rows + " " + css + " got " + layout.columns.resolved_css());
    }
  };
  check("width:10px;padding-left:15px", 25);
  check("width:10px;margin-left:5px", 15);
  check("width:10px", 10);
  check("height:100%;aspect-ratio:2;justify-self:start", ratio_width);
}

void reflow() {
  auto child = div().grid_placement(parse_grid_placement("height:100%;aspect-ratio:2;justify-self:start").value());
  auto middle = grid().grid_template(parse_grid_template("grid:50% / max-content").value())
      .grid_placement(parse_grid_placement("height:50%").value()).child(std::move(child));
  auto root = grid().grid_template(parse_grid_template("grid:1fr / max-content").value())
      .child(std::move(middle)).build();
  for (const float h : {120.F, 66.F, 0.F, 120.F}) {
    const auto& g = grid_test::grid_node(root);
    const auto snapshot = g.layout_grid({.constraints={{0, h}, {300, h}}});
    if (snapshot.columns.sizes.at(0) != h / 2)
      throw std::runtime_error("nested measurements leaked across resizes: " + snapshot.columns.resolved_css());
    grid_test::expect(g.children().at(0), 0, {{0, 0}, {h / 2, h / 4}});
  }
}

} // namespace

int main() {
  try {
    for (bool rtl : {false, true}) inheritance(rtl);
    reflow();
    projected("auto", 0);
    projected("40px", 80);
    projected("minmax(10px,40px)", 80);
    projected("20px auto", 40);
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
