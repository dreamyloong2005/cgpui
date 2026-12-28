#include "grid_test_support.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <algorithm>
#include <iostream>

namespace {
using namespace cgpui;

class Run final : public StyledElement, public GridIntrinsicMeasurement {
 public:
  Run() : StyledElement(Style{}) {}
  float grid_min_content_width(DpiScale) const override { return 70; }
  LayoutOutput layout(LayoutInput input) const override {
    const float h = input.constraints.max_size.width < 70 ? 60 : 30;
    const auto size = constrain_size({130, h}, input.constraints);
    set_layout_bounds({.size=size});
    return {.size=size};
  }
};

void stacking_inline() {
  auto root = grid().grid_template(parse_grid_template("display:grid-lanes;grid-lanes-direction:row",
      {.profile=GridCssProfile::lanes}).value())
      .child(grid().grid_template(parse_grid_template("display:grid;grid-template:subgrid / 100%").value())
          .grid_placement(parse_grid_placement("margin:0 5px").value())
          .child(std::make_unique<Run>())).build();
  for (const float w : {60.F, 110.F, 180.F, 60.F}) {
    LayoutInput input;
    input.constraints.max_size.width = input.constraints.min_size.width = w;
    const auto frame = grid_test::grid_node(root).layout_grid(input);
    if (frame.rows.sizes != std::vector<float>{30})
      throw std::runtime_error("stacking width used for wrapping: " + frame.rows.resolved_css());
    const float width = std::clamp(w - 10, 70.F, 130.F);
    grid_test::expect(grid_test::grid_node(root).children()[0], 0, {{5, 0}, {width, 30}});
  }
}

void block_edit() {
  auto node = std::make_unique<StyledElement>(Style{});
  auto& target = *node;
  auto root = grid().grid_template(parse_grid_template("display:grid-lanes;grid-template-columns:80px",
      {.profile=GridCssProfile::lanes}).value())
      .child(grid().grid_template(parse_grid_template("display:grid;grid-template-columns:subgrid").value())
          .child(div().child(std::move(node)))).build();
  for (float h : {0.F, 32.F, 12.F, 0.F}) {
    if (h) target.set_inline_style({.preferred_size=Size{0, h}});
    else target.set_inline_style({});
    const auto frame = grid_test::grid_node(root).layout_grid({});
    if (frame.box.size.height != h || target.layout_bounds()->size.height != h)
      throw std::runtime_error("stale descendant height");
  }
}
} // namespace

int main() {
  try {
    stacking_inline();
    block_edit();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
