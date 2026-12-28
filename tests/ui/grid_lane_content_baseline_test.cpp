#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/grid_css.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

class Line final : public StyledElement, public GridIntrinsicMeasurement {
 public:
  Line(float at, const char* css) : StyledElement(Style{}), at_(at) {
    set_grid_placement(parse_grid_placement(css).value());
  }
  float grid_min_content_width(DpiScale) const override { return 10; }
  std::optional<float> grid_baseline(Size, DpiScale, bool, bool width) const override {
    if (width) return {};
    return style().padding.top + at_;
  }
  LayoutOutput layout(LayoutInput input) const override {
    const auto& p = style().padding;
    const auto size = constrain_size({10, 20 + p.top + p.bottom}, input.constraints);
    set_layout_bounds({.size=size});
    return {.size=size};
  }
 private:
  float at_;
};

void content(bool last) {
  GridElement grid(parse_grid_template("display:inline grid-lanes;grid-template-rows:auto",
                                          {.profile=GridCssProfile::lanes}).value());
  grid.children().push_back(std::make_unique<Line>(last ? 6.F : 16.F,
      last ? "align-self:last baseline" : "align-self:baseline"));
  grid.children().push_back(std::make_unique<Line>(last ? 16.F : 6.F,
      last ? "align-self:self-end;align-content:last baseline" : "align-self:self-start;align-content:baseline"));
  const auto& small = dynamic_cast<const Line&>(*grid.children().back());
  for (bool snapshot : {false, true, false}) {
    const auto output = snapshot ? grid.layout_grid({}).box : grid.layout({});
    const auto p = small.style().padding;
    const auto bounds = small.layout_bounds().value();
    if (output.size.height != 30 || bounds.size.height != 30 || bounds.origin.y != 0 ||
        p.top != (last ? 0 : 10) || p.bottom != (last ? 10 : 0))
      throw std::runtime_error("content-aligned lane item lost its internal shim");
  }
  // Turn the same physical axis into the stacking axis. Grid 3 §6.5
  // no longer provides a shared row for the items' baselines.
  grid.set_grid_template(parse_grid_template("display:inline grid-lanes;grid-template-columns:10px 10px",
                                              {.profile=GridCssProfile::lanes}).value());
  if (grid.layout_grid({}).box.size.height != 20 || small.style().padding.top || small.style().padding.bottom)
    throw std::runtime_error("stacking-axis baseline alignment must use fallback");
}
} // namespace

int main() {
  try {
    content(false);
    content(true);
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
