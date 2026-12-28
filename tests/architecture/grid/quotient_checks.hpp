#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {
inline void check_grid_quotients() {
  check_limits({
    {"tests/architecture/grid/quotient_checks.hpp", 30},
    {"src/ui/grid_math_quotient.cpp", 40},
    {"src/ui/grid_calculation_percentage.cpp", 40},
    {"tests/ui/grid_css_quotient_test.cpp", 90},
  });
  const auto quotient = read("src/ui/grid_math_quotient.cpp");
  require(has(read("src/ui/grid_calculation_percentage.cpp"), "Formula::pure_percentage(") &&
              has(read("src/ui/grid_calculation_css.cpp"), "Formula::pure_percentage(") &&
              has(read("src/ui/grid_math.cpp"), "Formula::pure_percentage("),
          "Percentage range checking and serialization must share the same dependency test");
  require(has(quotient, "MathValue::quotient(") && has(quotient, "MathOp::quotient") &&
              has(read("src/ui/grid_math_operations.cpp"), "quotient(in, rhs)") &&
              has(read("src/ui/grid_calculation.cpp"), "MathOp::quotient") &&
              has(read("src/ui/grid_calculation_css.cpp"), "MathOp::quotient") &&
              has(read("src/ui/grid_calculation_storage.cpp"), "Formula::append(") &&
              has(read("tests/ui/mcpp.toml"), "grid_css_quotient_test.cpp"),
          "Grid dimension cancellation precedes resolution and preserves the deferred quotient");
}
} // namespace framework_checks
