#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {
inline void check_grid_extrema() {
  check_limits({
    {"tests/architecture/grid/extrema_checks.hpp", 25},
    {"src/ui/grid_math_extrema_internal.hpp", 30},
    {"src/ui/grid_math_extrema.cpp", 80},
    {"tests/ui/grid_css_extrema_test.cpp", 85},
  });
  const auto extrema = read("src/ui/grid_math_extrema.cpp");
  require(has(read("src/ui/grid_math.cpp"), "read_extremum(in,") &&
              has(read("src/ui/grid_css_value_math.cpp"), "read_extremum(in,") &&
              has(extrema, "MathSum extremum(") && has(extrema, "MathValue extremum(") &&
              has(read("tests/ui/mcpp.toml"), "grid_css_extrema_test.cpp"),
          "Grid min/max must simplify before serialization without losing typed validation");
}
} // namespace framework_checks
