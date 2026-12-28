#pragma once
#include "../framework_fixes_checks.hpp"
#include "ratio_normal_checks.hpp"
namespace framework_checks {
inline void check_grid_ratio_fit() {
  check_grid_ratio_normal();
  check_limits({
    {"tests/architecture/grid/ratio_fit_checks.hpp", 30},
    {"src/ui/element_grid_ratio_fit_internal.hpp", 20}, {"src/ui/element_grid_ratio_fit.cpp", 85},
    {"src/ui/element_grid_ratio_floor.cpp", 45},
    {"tests/ui/grid_ratio_fit_test.cpp", 100}, {"tests/ui/grid_ratio_row_fit_test.cpp", 70},
    {"tests/ui/grid_transfer_minimum_test.cpp", 95},
    {"src/ui/element_grid_transfer_minimum_internal.hpp", 30},
    {"src/ui/element_grid_transfer_minimum.cpp", 100},
  });
  require(has(read("src/ui/element_grid_layout.cpp"), "cap_transfer_minimum(") &&
              has(read("src/ui/element_grid_subgrid.cpp"), "cap_transfer_minimum(") &&
              has(read("src/ui/element_grid_subgrid_axis.cpp"), "fixed_track_maximum(") &&
              has(read("tests/ui/mcpp.toml"), "grid_transfer_minimum_test.cpp"),
          "Both independent and shared track contributions must limit transferred minima");
  const auto fit = read("src/ui/element_grid_ratio_fit.cpp"), setup = read("src/ui/element_grid_constraints.cpp");
  require(has(setup, "fit_ratio_item(") && has(setup, "ratio_floors(") &&
              has(fit, "Layout::block_width(") && has(fit, "parent.item_inline_space") &&
              has(read("src/ui/element_grid_dimensions.cpp"), "finish_ratio_fit(") &&
              has(fit, "transfer_ratio(") && has(read("tests/ui/mcpp.toml"), "grid_ratio_fit_test.cpp") &&
              has(fit, "ratio_floors(") && has(read("tests/ui/mcpp.toml"), "grid_ratio_row_fit_test.cpp"),
          "Grid item ratio fits must reuse intrinsic sizing and ratio transfer in both writing axes");
}
} // namespace framework_checks
