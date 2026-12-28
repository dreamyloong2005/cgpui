#pragma once
#include "../framework_fixes_checks.hpp"
namespace framework_checks {
inline void check_grid_steps() {
  check_limits({
    {"tests/architecture/grid/step_checks.hpp", 35},
    {"src/ui/grid_calculation_storage.cpp", 45},
    {"src/ui/grid_math_decimal_internal.hpp", 30},
    {"src/ui/grid_math_decimal.cpp", 65},
    {"src/ui/grid_math_fraction.cpp", 80},
    {"src/ui/grid_math_steps_internal.hpp", 20},
    {"src/ui/grid_math_steps.cpp", 60},
    {"src/ui/grid_css_steps_internal.hpp", 25},
    {"src/ui/grid_css_steps.cpp", 55},
    {"tests/ui/grid_css_stepped_math_test.cpp", 115},
  });
  require(has(read("src/ui/grid_math_steps.cpp"), "common_scale(a, b)") &&
              has(read("src/ui/grid_math_fraction.cpp"), "Decimal::product(") &&
              has(read("src/ui/grid_calculation.cpp"), "decimal_hundredths(") &&
              has(read("src/ui/element_grid_repeat_measure.cpp"), "decimal_hundredths("),
          "Step intervals, mixed formulas and auto repeats must share private decimal conversion");
  require(has(read("src/ui/grid_calculation_storage.cpp"), "struct GridCalculation::Data") &&
              !has(read("src/ui/grid_calculation.cpp"), "struct GridCalculation::Data") &&
              has(read("src/ui/grid_math_steps.cpp"), "double stepped(") &&
              has(read("src/ui/grid_math_operations.cpp"), "stepped(op,") &&
              has(read("src/ui/grid_calculation.cpp"), "stepped(term.step,") &&
              !has(read("src/ui/grid_math_steps.cpp"), "Cursor"),
          "Stepped values share one numeric implementation for folded and deferred calculations");
  require(has(read("src/ui/grid_css_value_math.cpp"), "step_text(") &&
              has(read("src/ui/grid_calculation_css.cpp"), "step_text(") &&
              has(read("tests/ui/mcpp.toml"), "grid_css_stepped_math_test.cpp"),
          "Specified and computed calculations must agree on the CSS syntax for stepped values");
}
} // namespace framework_checks
