#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/grid_css.hpp"
#include "cgpui/ui/grid_lanes.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

GridTemplate lanes(bool columns, std::string_view tracks) {
  const std::string axis = columns ? "grid-template-columns:" : "grid-template-rows:";
  return parse_grid_template("display:inline-grid-lanes;fit-tolerance:0px;" + axis +
                             std::string(tracks), {.profile=GridCssProfile::lanes}).value();
}

GridPlacement place(bool columns, std::string_view range) {
  const std::string axis = columns ? "grid-column:" : "grid-row:";
  return parse_grid_placement(axis + std::string(range)).value();
}

// Grid 3 §3.3.1: count N *unoccupied* tracks in addition to the
// explicitly occupied tracks. The count precedes actual placement.
void mixed_occupancy(bool columns) {
  const auto grid = lanes(columns, "repeat(auto-fit, 20px)");
  GridLaneItem items[]{{place(columns, "1"), .0F, .0F, -1, 15},
                       {place(columns, "3"), .0F, .0F, -1, 15},
                       {.stacking_size=10}, {.stacking_size=10}, {.stacking_size=10}};
  GridLaneOptions options{.columns=columns, .available=120};
  auto out = layout_grid_lanes(grid, items, options).value();
  if (out.tracks.sizes != std::vector<float>{20,20,20,20,20,0} ||
      out.areas[2].track != 1 || out.areas[3].track != 3 || out.areas[4].track != 4)
    throw std::runtime_error("auto-fit charged the explicit tracks against automatic occupancy");
  // A single span of three has the same budget as three single spans.
  items[2].placement = place(columns, "span 3");
  out = layout_grid_lanes(grid, std::span(items, 3), options).value();
  if (out.tracks.sizes != std::vector<float>{20,20,20,20,20,0} || out.areas[2].span != 3)
    throw std::runtime_error("auto-fit counted items instead of spans");
}

void repeated_pattern(bool columns) {
  const std::string tracks = "repeat(2, 20px 21px) repeat(auto-fit, [a] auto [b] min-content [c])";
  const GridLaneItem item[]{{place(columns, "5"), 30, 30, 30, 10}};
  for (bool stretch : {true, false}) {
    const auto grid = lanes(columns, tracks + (stretch ? "" : ";place-content:start"));
    const auto out = layout_grid_lanes(grid, item, {.columns=columns, .available=300}).value();
    // Only track 5 is occupied in the repeated pattern. It is also
    // the only auto track allowed to stretch into the remaining space.
    const float fifth = stretch ? 300 - 2 * (20 + 21) : 30;
    if (out.tracks.sizes != std::vector<float>{20,21,20,21,fifth,0,0,0,0,0} ||
        out.tracks.names.size() != 11 || out.tracks.names[6] != std::vector<std::string>{"c", "a"})
      throw std::runtime_error("auto-fit lost sizes or merged line names: " + out.tracks.resolved_css());
  }
}

void overlapping_ranges(bool columns) {
  auto grid = lanes(columns, "repeat(auto-fit, 20px)");
  const GridLaneItem items[]{{place(columns, "2 / 5")}, {place(columns, "2 / 3")},
                             {place(columns, "3 / 5")}, {.stacking_size=12}};
  for (const bool reverse : {false, true}) {
    grid.lanes->track_reverse = reverse;
    const auto out = layout_grid_lanes(grid, items, {.available=120}).value();
    const std::vector<float> expected = reverse ? std::vector<float>{0,20,20,20,0,20}
                                                : std::vector<float>{20,20,20,20,0,0};
    if (out.tracks.sizes != expected)
      throw std::runtime_error("auto-fit double-counted overlapping ranges: " + out.tracks.resolved_css());
  }
}

} // namespace

int main() {
  try {
    for (bool columns : {true, false}) {
      mixed_occupancy(columns);
      overlapping_ranges(columns);
      repeated_pattern(columns);
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
