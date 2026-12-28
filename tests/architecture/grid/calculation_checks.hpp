#pragma once

#include "../framework_fixes_checks.hpp"
#include "repeat_precision_checks.hpp"
#include "math_checks.hpp"
#include "quotient_checks.hpp"
#include "clamp_checks.hpp"
namespace framework_checks {
inline void check_grid_calculation() {
  check_grid_repeat_precision();
  check_grid_math();
  check_grid_quotients();
  check_grid_clamp();
  check_limits({
    {"include/cgpui/ui/grid_calculation.hpp", 50},
    {"src/ui/grid_calculation_internal.hpp", 45},
    {"src/ui/grid_calculation.cpp", 110},
    {"src/ui/grid_calculation_css.cpp", 85},
    {"src/ui/grid_item_limit.cpp", 25},
    {"tests/ui/grid_calculation_test.cpp", 130},
    {"tests/ui/grid_item_math_test.cpp", 130},
    {"src/ui/grid_track_sections_internal.hpp", 20},
    {"src/ui/element_grid_interpolation_sections.cpp", 80},
    {"tests/ui/grid_interpolation_sections_test.cpp", 100},
    {"tests/ui/grid_implicit_interpolation_test.cpp", 90},
  });
  const auto sections = read("src/ui/element_grid_interpolation_sections.cpp");
  require(has(sections, "void mix_tracks(") && has(sections, "ordinary_track(") &&
              has(sections, "mix_implicit(result.auto_rows,") &&
              has(sections, "mix_implicit(result.auto_columns,") &&
              has(read("src/ui/grid_css_serialize_tracks.cpp"), "ordinary_track(") &&
              has(read("src/ui/element_grid_interpolation_tracks.cpp"), "GridTrack mix_track(") &&
              !has(sections, "repeat_tracks(") && !has(sections, "serialize_grid_css("),
          "interpolation and serialization must agree on unexpanded computed repeat sections");
  const auto leaf = read("include/cgpui/ui/grid_calculation.hpp");
  require(has(leaf, "class GridCalculation") && !has(leaf, "std::vector") &&
              !has(leaf, "_internal.hpp") &&
              has(read("include/cgpui/ui/grid_track.hpp"), "grid_calculation.hpp") &&
              has(read("src/ui/grid_calculation.cpp"), "GridCalculation::resolve(") &&
              has(read("src/ui/grid_calculation_css.cpp"), "GridCalculation::css(") &&
              has(read("src/ui/grid_math_value.cpp"), "MathValue::compare(") &&
              !has(read("src/ui/element_grid_sizing.cpp"), "grid_css_"),
          "Grid comparison math must separate parsing, serialization and used-value resolution");
  require(has(read("src/ui/element_grid_sizing.cpp"), "calculation.resolve(") &&
              has(read("src/ui/element_grid_repeat_measure.cpp"), "t.lower_calculation") &&
              has(read("src/ui/grid_item_limit.cpp"), "GridItemLimit::resolve(") &&
              has(read("tests/ui/mcpp.toml"), "grid_calculation_test.cpp") &&
              has(read("tests/ui/mcpp.toml"), "grid_item_math_test.cpp"),
          "deferred percentages must reach Grid track, repeat and item layout");
}

} // namespace framework_checks
