#pragma once
#include "../framework_fixes_checks.hpp"

namespace framework_checks {
inline void check_grid_ratio_normal() {
  check_limits({
    {"tests/architecture/grid/ratio_normal_checks.hpp", 25},
    {"src/ui/element_grid_ratio_normal.cpp", 60},
    {"tests/ui/grid_ratio_normal_test.cpp", 105}, {"tests/ui/grid_ratio_transfer_axes_test.cpp", 75},
    {"tests/ui/grid_ratio_cyclic_test.cpp", 70},
  });
  const auto setup = read("src/ui/element_grid_constraints.cpp");
  const auto fit = read("src/ui/element_grid_ratio_normal.cpp");
  require(has(setup, "fit_normal_ratio(") && has(setup, "ratio_floors(") &&
              setup.find("fit_normal_ratio(") < setup.find("ratio_floors(") &&
              has(fit, "GridAlign::normal") && has(fit, "constrain_css_item(") &&
              has(read("tests/ui/mcpp.toml"), "grid_ratio_transfer_axes_test.cpp") &&
              has(read("tests/ui/mcpp.toml"), "grid_ratio_normal_test.cpp"),
          "Normal ratio sizing resolves transferred bounds before content floors");
  require(has(read("src/ui/element_grid_ratio_floor.cpp"), "preferred_item_size(") &&
              has(read("tests/ui/mcpp.toml"), "grid_ratio_cyclic_test.cpp"),
          "Grid ratio floors share cyclic percentage resolution with preferred sizes");
}
} // namespace framework_checks
