#pragma once
#include "../framework_fixes_checks.hpp"
namespace framework_checks {
inline void check_grid_repeat_precision() {
  check_limits({
    {"tests/architecture/grid/repeat_precision_checks.hpp", 25},
    {"src/ui/element_grid_repeat_measure_internal.hpp", 30},
    {"src/ui/element_grid_repeat_measure.cpp", 95},
    {"tests/ui/grid_repeat_decimal_test.cpp", 55},
    {"tests/ui/grid_repeat_precision_test.cpp", 65},
    {"tests/ui/grid_repeat_interpolation_test.cpp", 90},
  });
  const auto repeat = read("src/ui/element_grid_repeat_measure.cpp");
  require(has(repeat, "remaining_.ratio(cost)") && has(repeat, "Formula::hundredths(") &&
              has(read("src/ui/element_grid_repeat.cpp"), "measure.count(pattern)") &&
              has(read("tests/ui/mcpp.toml"), "grid_repeat_decimal_test.cpp") &&
              has(read("src/ui/grid_calculation.cpp"), "Decimal Formula::hundredths(") &&
              !has(read("include/cgpui/ui/grid_calculation.hpp"), "hundredths") &&
              has(read("tests/ui/mcpp.toml"), "grid_repeat_precision_test.cpp"),
          "Grid repeat expansion shares the private formula evaluator before float conversion");
  require(has(read("tests/ui/mcpp.toml"), "grid_repeat_interpolation_test.cpp"),
          "Fixed and automatic repeat interpolation need independent checks on both axes");
}
} // namespace framework_checks
