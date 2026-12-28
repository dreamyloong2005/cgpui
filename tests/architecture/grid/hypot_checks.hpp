#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {
inline void check_grid_hypot() {
  check_limits({
    {"tests/architecture/grid/hypot_checks.hpp", 30},
    {"src/ui/grid_math_hypot_internal.hpp", 25},
    {"src/ui/grid_math_hypot.cpp", 45},
    {"tests/ui/grid_css_hypot_test.cpp", 105},
  });
  const auto folded = read("src/ui/grid_math_hypot.cpp");
  require(has(folded, "MathValue::hypotenuse(") && has(folded, "vector_length(") &&
              has(folded, "MathOp::hypotenuse") &&
              has(read("src/ui/grid_css_value_math.cpp"), "vector_length(") &&
              has(read("src/ui/grid_calculation.cpp"), "vector_length(") &&
              has(read("src/ui/grid_calculation_css.cpp"), "MathOp::hypotenuse") &&
              has(read("tests/ui/mcpp.toml"), "grid_css_hypot_test.cpp"),
          "Grid vector lengths use one norm for specified, computed and used values");
}
} // namespace framework_checks
