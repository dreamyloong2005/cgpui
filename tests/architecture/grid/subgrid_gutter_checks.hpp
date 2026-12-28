#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_grid_subgrid_gutters() {
  check_limits({
    {"tests/architecture/grid/subgrid_gutter_checks.hpp", 30},
    {"src/ui/element_grid_subgrid_insets.cpp", 65},
    {"tests/ui/grid_subgrid_gutter_layers_test.cpp", 120},
  });
  const auto insets = read("src/ui/element_grid_subgrid_insets.cpp");
  require(has(insets, "void finish_projection(") && has(insets, "void merge_projected(") &&
              has(read("src/ui/element_grid_subgrid.cpp"), "finish_projection(") &&
              has(read("src/ui/element_grid_subgrid_edges.cpp"), "merge_projected(") &&
              has(read("src/ui/element_grid_lane_projection.cpp"), "merge_projected(") &&
              has(read("tests/ui/mcpp.toml"), "grid_subgrid_gutter_layers_test.cpp"),
          "Shared tracks and automatic lanes must use the same signed subgrid inset projection");
}

} // namespace framework_checks
