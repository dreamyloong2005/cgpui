#include "cgpui/ui/grid_css.hpp"
#include "cgpui/ui/grid_lane_ratio.hpp"

#include <iostream>
#include <limits>
#include <stdexcept>

int main() {
  using namespace cgpui;
  try {
    const GridCssContext ctx{.profile=GridCssProfile::lanes};
    const auto columns = parse_grid_template(
        "display:inline-grid-lanes;grid-template-columns:repeat(auto-fill,50px)", ctx).value();
    GridLaneOptions options{.intrinsic=true};
    auto layout = layout_grid_lane_ratio(columns, {}, options, {2, 1}, 60).value();
    if (layout.grid_size != 150 || layout.stacking_extent != 75 || layout.tracks.sizes.size() != 3)
      throw std::runtime_error("ratio minimum not transferred before automatic repetition");
    options.stacking_extent = 45;
    layout = layout_grid_lane_ratio(columns, {}, options, {2, 1}).value();
    if (layout.grid_size != 90 || layout.tracks.sizes.size() != 1)
      throw std::runtime_error("definite cross size not transferred");
    const auto rows = parse_grid_template(
        "display:inline-grid-lanes;grid-template-rows:repeat(auto-fill,auto)", ctx).value();
    const GridLaneItem item{{}, 50, 50, 50, 10};
    options = {.columns=false, .intrinsic=true, .minimum=60};
    layout = layout_grid_lane_ratio(rows, {&item, 1}, options, {2, 1}).value();
    if (layout.stacking_extent != 120 || layout.grid_size != 60 || layout.tracks.sizes.size() != 1)
      throw std::runtime_error("row-lane inline minimum was lost");
    const auto single = parse_grid_template(
        "display:grid-lanes;grid-template-rows:auto;align-content:center", ctx).value();
    options = {.columns=false, .intrinsic=true, .stacking_extent=100};
    layout = layout_grid_lane_ratio(single, {&item, 1}, options, {2, 1}, 0, 50).value();
    if (layout.stacking_extent != 50 || layout.grid_size != 50 || layout.areas[0].grid_offset != 0)
      throw std::runtime_error("transferred maximum bypassed the automatic block minimum");
    options.minimum = 0;
    layout = layout_grid_lane_ratio(single, {&item, 1}, options, {2, 1}, 0, 50).value();
    if (layout.stacking_extent != 50 || layout.grid_size != 25 || layout.areas[0].grid_offset != -12.5F)
      throw std::runtime_error("zero block minimum must allow centered overflow");
    layout = layout_grid_lane_ratio(single, {&item, 1}, options, {2, 1}, 60, 50).value();
    if (layout.stacking_extent != 60 || layout.grid_size != 30)
      throw std::runtime_error("stacking minimum must win over its conflicting maximum");
    if (layout_grid_lane_ratio(rows, {}, options, {1, 0}) ||
        layout_grid_lane_ratio(rows, {}, options, {1, 1}, 0, -1) ||
        layout_grid_lane_ratio(rows, {}, options, {1, 1}, -2) ||
        layout_grid_lane_ratio(rows, {}, options, {std::numeric_limits<float>::infinity(), 1}))
      throw std::runtime_error("accepted invalid ratio");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
