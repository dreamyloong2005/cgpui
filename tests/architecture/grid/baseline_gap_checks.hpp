#pragma once
#include "../framework_fixes_checks.hpp"

namespace framework_checks {
inline void check_grid_baseline_gaps() {
  check_limits({
    {"tests/architecture/grid/baseline_gap_checks.hpp", 25},
    {"src/ui/element_grid_baseline_gaps_internal.hpp", 50},
    {"src/ui/element_grid_baseline_gaps.cpp", 115},
    {"tests/ui/grid_subgrid_baseline_gap_test.cpp", 110},
  });
  const auto projection = read("src/ui/element_grid_baseline_gaps.cpp");
  require(has(projection, "GapProjection::capture()") && has(projection, "resolve_baseline_gaps(") &&
              has(read("src/ui/element_grid_subgrid.cpp"), "gaps.capture()") &&
              has(read("src/ui/element_grid_baselines.cpp"), "resolve_baseline_gaps(") &&
              has(read("tests/ui/mcpp.toml"), "grid_subgrid_baseline_gap_test.cpp"),
          "Shared baseline alignment must resolve nested gaps against the final track allocations");
}
} // namespace framework_checks
