#include "cgpui/ui/grid_css.hpp"
#include "cgpui/ui/grid_lane_container_baseline.hpp"

#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace cgpui;
constexpr GridCssContext draft{.profile=GridCssProfile::lanes};

void dense() {
  auto grid = parse_grid_template(
      "display:grid-lanes;grid-template-columns:1fr 1fr;grid-lanes-pack:dense;row-gap:10px", draft).value();
  const GridLaneItem items[]{
      {.placement=parse_grid_placement("grid-column:1").value(), .stacking_size=80},
      {.placement=parse_grid_placement("grid-column:1 / span 2").value(), .stacking_size=20},
      {.placement=parse_grid_placement("grid-column:2").value(), .stacking_size=30}};
  const auto layout = layout_grid_lanes(grid, items, {.available=200}).value();
  if (!layout.areas[2].first_in_track || layout.areas[2].last_in_track ||
      layout.areas[1].first_in_track || !layout.areas[1].last_in_track)
    throw std::runtime_error("dense edge selection used document order");
  GridLaneStackingBaselines metrics[]{{}, {6, 19}, {}};
  const float synth[]{80, 20, 30};
  const auto result = grid_lane_stacking_baselines(layout, metrics, synth).value();
  if (result.first != 30 || result.last != 109)
    throw std::runtime_error("a non-edge spanner supplied the first baseline");
  metrics[0].first = 65;
  if (grid_lane_stacking_baselines(layout, metrics, synth)->first != 65)
    throw std::runtime_error("synthesis displaced a natural line");
  metrics[2].first = std::numeric_limits<float>::infinity();
  if (grid_lane_stacking_baselines(layout, metrics, synth) ||
      grid_lane_stacking_baselines(layout, {}, synth))
    throw std::runtime_error("invalid baseline metrics were accepted");
}

void placement_not_ink() {
  const auto grid = parse_grid_template(
      "display:grid-lanes;grid-template-columns:1fr 1fr", draft).value();
  const auto a = parse_grid_placement("grid-column:1").value();
  const auto b = parse_grid_placement("grid-column:2").value();
  const GridLaneItem items[]{{a, 0, 0, -1, 40}, {b, 0, 0, -1, 50}, {a, 0, 0, -1, -15}};
  const auto layout = layout_grid_lanes(grid, items, {.available=200}).value();
  const GridLaneStackingBaselines metrics[]{{15, 35}, {4, 15}, {-60, -50}};
  const float synth[]{40, 50, -15};
  const auto result = grid_lane_stacking_baselines(layout, metrics, synth).value();
  if (result.first != 4 || result.last != 15)
    throw std::runtime_error("negative margins changed placement order");
  const auto empty = layout_grid_lanes(grid, {}, {.available=200}).value();
  const auto none = grid_lane_stacking_baselines(empty, {}, {}).value();
  if (none.first || none.last) throw std::runtime_error("empty lanes exported a baseline");
}
} // namespace

int main() {
  try {
    dense();
    placement_not_ink();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
