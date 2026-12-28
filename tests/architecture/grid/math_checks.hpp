#pragma once

#include "../framework_fixes_checks.hpp"
#include "step_checks.hpp"
#include "hypot_checks.hpp"
#include "extrema_checks.hpp"

namespace framework_checks {

inline void check_grid_math() {
  check_grid_steps();
  check_grid_hypot();
  check_grid_extrema();
  check_limits({
    {"tests/architecture/grid/math_checks.hpp", 35},
    {"src/ui/grid_math_value_internal.hpp", 35},
    {"src/ui/grid_math_value.cpp", 95},
    {"src/ui/grid_math_operations.cpp", 65},
    {"src/ui/grid_css_math_sum.cpp", 75},
    {"src/ui/grid_css_math_sum_internal.hpp", 35},
    {"tests/ui/grid_css_absolute_math_test.cpp", 115},
  });
  require(has(read("src/ui/grid_css_value_math.cpp"), "grid_css_math_sum_internal.hpp") &&
              has(read("src/ui/grid_calculation_css.cpp"), "grid_css_math_sum_internal.hpp") &&
              has(read("src/ui/grid_css_math_sum.cpp"), "MathSum::text() const"),
          "computed and specified math must share term ordering and sign serialization");
  const auto operations = read("src/ui/grid_math_operations.cpp");
  require(has(operations, "MathValue::unary(") && has(operations, "MathValue::product(") &&
              !has(operations, "GridCalculation::resolve(") &&
              has(read("tests/ui/mcpp.toml"), "grid_css_absolute_math_test.cpp"),
          "Typed math operations build deferred values without resolving a layout basis");
}

} // namespace framework_checks
