#pragma once
#include "../framework_fixes_checks.hpp"
#include "fragment_descendant_checks.hpp"
namespace framework_checks {
inline void check_grid_fragment_absolute() {
  check_grid_fragment_descendants();
  check_limits({
    {"tests/architecture/grid/fragment_absolute_checks.hpp", 40},
    {"src/ui/element_grid_position_lines.cpp", 35},
    {"src/ui/element_grid_fragment_absolute_internal.hpp", 25},
    {"src/ui/element_grid_fragment_absolute.cpp", 85},
    {"src/ui/element_grid_fragment_anchor.cpp", 70},
    {"tests/ui/grid_fragment_absolute_test.cpp", 110},
    {"tests/ui/grid_positioned_break_panels.hpp", 85},
    {"tests/ui/grid_positioned_break_wpt_test.cpp", 145},
    {"tests/ui/grid_coincident_break_wpt_test.cpp", 145},
  });
  const auto suite = read("tests/ui/mcpp.toml");
  const auto placed = read("src/ui/element_grid_fragment_absolute.cpp");
  const auto anchor = read("src/ui/element_grid_fragment_anchor.cpp");
  const auto replay = read("tests/ui/grid_positioned_break_wpt_test.cpp");
  require(has(read("src/ui/element_grid_position_edges.cpp"), "positioned_lines(") &&
              has(read("src/ui/element_grid_fragment_exports.cpp"), "positioned_lines(") &&
              has(placed, "fragment_interval(") &&
              has(read("src/ui/element_grid_fragment_viewport.cpp"), "fragment_absolute(") &&
              has(anchor, "placement.position(") && has(anchor, "static_alignment(") &&
              !has(placed, ".layout(") && !has(anchor, ".layout(") &&
              has(suite, "grid_fragment_absolute_test.cpp"),
          "Positioned fragments must share resolved Grid lines and alignment without changing child layout");
  require(has(suite, "grid_positioned_break_wpt_test.cpp") && has(replay, "external_unfragmented") &&
              has(replay, "layout_grid_fragment_flow(") && has(replay, "grid_wpt::clipped_fill(") &&
              has(read("tests/ui/grid_positioned_break_panels.hpp"), "external_containing_block"),
          "Check absolute source and destination clips under both kinds of external containing block");
  const auto same = read("tests/ui/grid_coincident_break_wpt_test.cpp");
  require(has(suite, "grid_coincident_break_wpt_test.cpp") && has(same, "grid-row-start:2;grid-row-end:2") &&
              has(same, "paint_grid_fragment_slice(") && has(same, "flow.background_fills") && has(same, "grid_wpt::clipped_fill("),
          "Coincident Grid lines need real clipped paint and separate background continuations");
}
} // namespace framework_checks
