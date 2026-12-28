#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_grid_clamp() {
  check_limits({
    {"src/ui/grid_css_clamp_internal.hpp", 45},
    {"src/ui/grid_css_clamp.cpp", 50},
    {"tests/ui/grid_clamp_bounds_test.cpp", 100},
  });
  require(has(read("src/ui/grid_math.cpp"), "read_clamp(in,") &&
              has(read("src/ui/grid_css_value_math.cpp"), "read_clamp(in,") &&
              has(read("src/ui/grid_css_clamp_internal.hpp"), "in.take(\"none\")") &&
              has(read("src/ui/grid_css_clamp.cpp"), ".compare(in, op,") &&
              has(read("tests/ui/mcpp.toml"), "grid_clamp_bounds_test.cpp"),
          "Grid clamp bounds share a grammar and reduce to the typed comparison operations");
}

} // namespace framework_checks
