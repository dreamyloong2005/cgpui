#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_grid_overflow() {
  check_limits({
    {"tests/architecture/grid/overflow_checks.hpp", 40},
    {"include/cgpui/ui/grid_overflow.hpp", 22},
    {"src/ui/grid_overflow.cpp", 35},
    {"src/ui/grid_css_overflow_internal.hpp", 20},
    {"src/ui/grid_css_overflow.cpp", 85},
    {"src/ui/element_grid_overflow_policy_internal.hpp", 25},
    {"src/ui/element_grid_overflow_policy.cpp", 70},
    {"src/ui/element_grid_overflow_path_internal.hpp", 25},
    {"src/ui/element_grid_overflow_path.cpp", 32},
    {"tests/ui/grid_css_overflow_test.cpp", 100},
    {"tests/ui/grid_overflow_axes_test.cpp", 95},
  });
  const auto tests = read("tests/ui/mcpp.toml");
  require(has(read("include/cgpui/ui/grid_overflow.hpp"), "struct GridOverflowAxes") &&
              has(read("src/ui/grid_overflow.cpp"), "GridOverflowAxes::computed(") &&
              has(read("src/ui/grid_css_template.cpp"), "overflow_property(") &&
              has(read("src/ui/grid_css_placement.cpp"), "overflow_property(") &&
              has(read("src/ui/grid_css_value_logical.cpp"), "compute_overflow(") &&
              has(read("src/ui/grid_css_serialize.cpp"), "overflow_text(") &&
              has(tests, "grid_css_overflow_test.cpp"),
          "Grid items, containers and CSSOM must share computed axis overflow");
  require(has(read("src/ui/element_grid_limits.cpp"), "scrollable(element,") &&
              has(read("src/ui/element_grid_layer_clip.cpp"), "overflow_clip(box)") &&
              has(read("src/ui/element_grid_overflow.cpp"), "overflow_axes(") &&
              has(read("src/ui/element_grid_overflow_path.cpp"), "exports_anchor(host, child)") &&
              has(tests, "grid_overflow_axes_test.cpp"),
          "Grid minima, clipping and propagated extents must use the common overflow policy");
}

} // namespace framework_checks
