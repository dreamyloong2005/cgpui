#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_grid_placement() {
  check_limits({
    {"tests/architecture/grid/placement_checks.hpp", 30},
    {"src/ui/element_grid_placement.cpp", 155},
    {"src/ui/element_grid_occupancy_internal.hpp", 25},
    {"src/ui/element_grid_occupancy.cpp", 50},
    {"tests/ui/grid_placement_conflicts_test.cpp", 90},
    {"tests/ui/grid_placement_occupancy_test.cpp", 100},
    {"tests/ui/grid_placement_wrap_test.cpp", 65},
  });
  const auto placement = read("src/ui/element_grid_placement.cpp");
  const auto occupancy = read("src/ui/element_grid_occupancy.cpp");
  require(has(placement, "occupied.next(item, pinned)") &&
              !has(placement, "class Occupancy") &&
              has(occupancy, "Occupancy::add(") && has(occupancy, "Occupancy::next(") &&
              has(read("tests/ui/mcpp.toml"), "grid_placement_wrap_test.cpp"),
          "Keep interval lookup private and separate from the Grid auto-placement cursor");
}

} // namespace framework_checks
