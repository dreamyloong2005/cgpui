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

void dynamic_minimum() {
  GridElement root(lanes(false, "repeat(auto-fill, 50px)"), {.base={.preferred_size={100,0}}});
  // The containing block supplies the resolved minimum on each reflow.
  for (const auto [basis, count] : {std::pair{0,1}, {100,2}, {200,3}, {100,2}, {0,1}}) {
    root.set_inline_style({.min_size=Size{0, basis * .6F}});
    const auto out = root.layout_grid({});
    if (out.rows.sizes != std::vector<float>(count, 50) || out.box.size.height != 50 * count)
      throw std::runtime_error("auto-fill did not recompute the least count satisfying the new minimum");
  }
}

void spanning_minimum() {
  const auto grid = lanes(true, "minmax(15px, min-content) max-content auto");
  const GridLaneItem items[]{{place(true, "1"), 30, 70}, {place(true, "1 / 3"), 20, 60},
                             {place(true, "1")}, {place(true, "2")}, {place(true, "3")}};
  const auto out = layout_grid_lanes(grid, items, {.available=100}).value();
  if (out.tracks.sizes != std::vector<float>{30,30,40})
    throw std::runtime_error("spanning lane skipped the non-affected track");
}
} // namespace

int main() {
  try {
    dynamic_minimum();
    spanning_minimum();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
