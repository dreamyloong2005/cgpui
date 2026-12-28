#include "cgpui/ui/grid_css.hpp"
#include "cgpui/ui/grid_lane_containment.hpp"

#include <iostream>
#include <limits>
#include <stdexcept>

int main() {
  using namespace cgpui;
  try {
    const GridLaneItem items[]{{{}, 80, 80, 80, 120}};
    const auto grid = parse_grid_template("grid-template-columns:40px 30px;column-gap:6px").value();
    GridLaneOptions options{.intrinsic=true};
    auto out = layout_size_contained_grid_lanes(grid, items, options, {}).value();
    if (out.grid_size != 76 || out.stacking_extent != 0 || out.stacking_size != 120)
      throw std::runtime_error("expected empty explicit tracks and overflowing actual content");
    out = layout_size_contained_grid_lanes(grid, items, options, {.width=15, .height=10}).value();
    if (out.grid_size != 15 || out.stacking_extent != 10 || out.tracks.sizes.at(0) != 40)
      throw std::runtime_error("intrinsic size must override, not enlarge the empty track total");
    options.minimum = 50;
    out = layout_size_contained_grid_lanes(grid, items, options, {.width=10, .height=0}).value();
    if (out.grid_size != 50 || out.stacking_extent != 0)
      throw std::runtime_error("minimum or explicit zero ignored");
    const auto rows = parse_grid_template("grid-template-rows:auto").value();
    options = {.columns=false, .intrinsic=true};
    out = layout_size_contained_grid_lanes(rows, {}, options, {.width=50, .empty_control={13,70}}).value();
    if (out.grid_size != 70 || out.stacking_extent != 50)
      throw std::runtime_error("unoverridden control dimension lost");
    const auto vertical = parse_grid_template("writing-mode:vertical-lr;grid-template-rows:auto").value();
    out = layout_size_contained_grid_lanes(vertical, {}, options, {.width=30, .empty_control={13,70}}).value();
    if (out.grid_size != 30 || out.stacking_extent != 70)
      throw std::runtime_error("contained physical dimensions transposed");
    options = {.available=42, .stacking_extent=23};
    out = layout_size_contained_grid_lanes(grid, items, options, {.width=15, .height=10}).value();
    if (out.grid_size != 42 || out.stacking_extent != 23)
      throw std::runtime_error("intrinsic overrides replaced definite dimensions");
    for (const bool columns : {true, false}) {
      const auto t = parse_grid_template(columns ? "contain:inline-size;grid-template-columns:auto"
                                                 : "contain:inline-size;grid-template-rows:auto",
                                         {.profile=GridCssProfile::lanes}).value();
      out = layout_size_contained_grid_lanes(t, items, {.columns=columns, .intrinsic=true},
                                            {.width=50, .height=9}).value();
      if (out.grid_size != (columns ? 50 : 80) || out.stacking_extent != (columns ? 120 : 50))
        throw std::runtime_error("inline containment discarded the real block contribution");
    }
    if (layout_size_contained_grid_lanes({}, {}, {}, {.height=-2}) ||
        layout_size_contained_grid_lanes({}, {}, {}, {.width=std::numeric_limits<float>::infinity()}))
      throw std::runtime_error("accepted invalid contained size");
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
