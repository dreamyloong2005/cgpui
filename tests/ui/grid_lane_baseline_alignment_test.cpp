#include "cgpui/ui/grid_css.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"
#include "cgpui/ui/grid_lanes.hpp"
#include "cgpui/ui/element_grid.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;
constexpr GridCssContext draft{.profile=GridCssProfile::lanes};

void fallback() {
  for (const bool last : {true, false}) {
    const auto value = last ? "last baseline" : "first baseline";
    const auto text = std::string("place-content:") + value;
    const auto grid = parse_grid_template("display:grid-lanes;grid-template-rows:20px;"+text, draft).value();
    const auto expected = last ? GridDistribution::last_baseline : GridDistribution::baseline;
    if (grid.align_content != expected || grid.justify_content != GridDistribution::start ||
        parse_grid_template(serialize_grid_css(grid), draft).value().align_content != expected ||
        grid_css_value(text, "justify-content").value() != "start" ||
        grid_css_value(text, "align-content").value() != (last ? "last baseline" : "baseline"))
      throw std::runtime_error("place-content did not preserve the baseline shorthand");
    const GridLaneItem item[]{{.stacking_size=8}};
    for (const float extent : {10.F, 60.F}) {
      const auto lanes = layout_grid_lanes(grid, item, {.columns=false, .available=extent}).value();
      if (lanes.areas[0].grid_offset != (last && extent > 20 ? 40 : 0))
        throw std::runtime_error("incorrect fallback for unshared content baseline");
    }
  }
  if (parse_grid_template("justify-content:baseline") || parse_grid_template("place-content:safe baseline") ||
      parse_grid_template("align-content:last") || parse_grid_template("place-content:baseline last baseline"))
    throw std::runtime_error("invalid content baseline accepted");
}

class Vertical final : public StyledElement, public GridIntrinsicMeasurement {
 public:
  explicit Vertical(float w) : StyledElement(Style{.preferred_size={w, 20}}) {
    set_grid_placement(parse_grid_placement("writing-mode:vertical-rl").value());
  }
  float grid_min_content_width(DpiScale) const override { return 16; }
  std::optional<float> grid_baseline(Size size, DpiScale, bool last, bool width) const override {
    if (width) return last ? 8.F : size.width - 8;
    return {};
  }
};

void opposing_lines() {
  for (const bool last : {true, false}) {
    const auto css = std::string("display:grid-lanes;grid-template-columns:80px;justify-items:") +
        (last ? "last baseline" : "baseline");
    GridElement root(parse_grid_template(css, draft).value());
    root.children().push_back(std::make_unique<Vertical>(64));
    root.children().push_back(std::make_unique<Vertical>(16));
    (void)root.layout_grid({});
    if (root.children()[0]->layout_bounds()->origin.x != (last ? 0 : 16) ||
        root.children()[1]->layout_bounds()->origin.x != (last ? 0 : 64))
      throw std::runtime_error("vertical-rl measurement picked the opposite line");
  }
}

void measured_group() {
  const auto grid = parse_grid_template(
      "display:grid-lanes;grid-template-rows:25px;align-items:last baseline", draft).value();
  const GridLaneItem items[]{
      {.min_content=20, .max_content=20, .stacking_size=10, .baseline=GridLaneBaseline{16}},
      {.min_content=20, .max_content=20, .stacking_size=10, .baseline=GridLaneBaseline{2}}};
  const auto result = layout_grid_lanes(grid, items, {.columns=false, .available=25}).value();
  // A 34px group in one 25px lane: both boxes move 9px toward
  // end. The virtual sizing pass cannot change the fixed track.
  if (result.tracks.sizes != std::vector<float>{25} ||
      result.areas.at(0).baseline_shift != -9 || result.areas.at(1).baseline_shift != 5)
    throw std::runtime_error("measured lane baseline group ignored safe overflow");
}
} // namespace

int main() {
  try {
    fallback();
    opposing_lines();
    measured_group();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
