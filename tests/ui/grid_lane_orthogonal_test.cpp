#include "grid_test_support.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// Two 8px words separated by one 8px space. Each vertical line
// contributes 15px to the horizontal stacking axis.
class VerticalWords final : public StyledElement, public GridIntrinsicMeasurement {
 public:
  VerticalWords() : StyledElement(Style{}) {
    set_grid_placement(parse_grid_placement("writing-mode:vertical-rl").value());
  }
  float grid_min_content_width(DpiScale) const override { return 15; }
  std::optional<float> grid_min_content_height(DpiScale) const override { return 8; }
  LayoutOutput layout(LayoutInput input) const override {
    const auto size = constrain_size({input.constraints.max_size.height < 24 ? 30.F : 15.F, 24},
                                     input.constraints);
    set_layout_bounds({.size=size});
    return {.size=size};
  }
};

void intrinsic_rows(std::string_view sizing) {
  auto lanes = parse_grid_template(std::string("display:inline-grid-lanes;grid-template-rows:15px;"
      "column-gap:2px;") + std::string(sizing), {.profile=GridCssProfile::lanes}).value();
  auto first = std::make_unique<VerticalWords>();
  auto& words = *first;
  auto root = grid().grid_template(lanes).child(std::move(first)).child(div().w(15)).build();
  for (float height : {0.F, 20.F, 0.F}) {
    if (height) words.set_inline_style({.preferred_size=Size{0, height}});
    else words.set_inline_style({});
    const auto frame = grid_test::grid_node(root).layout_grid({});
    // Only an authored height constrains the intrinsic probe. Final
    // row placement wraps in both cases, and its overflow is retained.
    if (frame.box.size.width != (height ? 47 : 32) || frame.scroll_size.width != 47)
      throw std::runtime_error("orthogonal row shrink-wrap width: " + std::to_string(frame.box.size.width) +
                               " scroll: " + std::to_string(frame.scroll_size.width));
    grid_test::expect(root, 0, {{0, 0}, {30, height ? height : 15}});
    grid_test::expect(root, 1, {{32, 0}, {15, 15}});
  }
}
} // namespace

int main() {
  try {
    for (auto mode : {"", "inline-size:min-content", "inline-size:max-content", "inline-size:fit-content"})
      intrinsic_rows(mode);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
