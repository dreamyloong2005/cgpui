#pragma once

#include "../framework_fixes_checks.hpp"
#include "fragment_zero_checks.hpp"
#include "fragment_line_limit_checks.hpp"

namespace framework_checks {
inline void check_grid_fragment_opportunities() {
  check_grid_fragment_zero();
  check_grid_fragment_line_limits();
  check_limits({
    {"tests/architecture/grid/fragment_opportunity_checks.hpp", 45},
    {"src/ui/element_grid_fragment_cuts_internal.hpp", 25},
    {"src/ui/element_grid_fragment_cuts.cpp", 60},
    {"src/ui/element_grid_fragment_prefixes.cpp", 80},
    {"tests/ui/grid_fragment_avoid_test.cpp", 90},
    {"tests/ui/grid_fragment_avoid_peers_test.cpp", 75},
    {"tests/ui/grid_fragment_lines_test.cpp", 105},
    {"tests/ui/grid_fragment_stack_edges_test.cpp", 85},
    {"tests/ui/grid_line_break_wpt_test.cpp", 150},
    {"tests/ui/grid_avoid_break_wpt_test.cpp", 150},
  });
  const auto suite = read("tests/ui/mcpp.toml");
  const auto cuts = read("src/ui/element_grid_fragment_cuts.cpp");
  const auto prefixes = read("src/ui/element_grid_fragment_prefixes.cpp");
  const auto avoid = read("tests/ui/grid_avoid_break_wpt_test.cpp");
  require(has(suite, "grid_avoid_break_wpt_test.cpp") && has(avoid, "grid_wpt::clipped_fill(") &&
              has(avoid, "item.paint(ink)") && has(avoid, "layout_grid_fragment_flow("),
          "Avoidance checks must use the clipped child ink rather than the wrapper bounds");
  require(has(prefixes, "FragmentTrackPlan::prepare_prefixes(") &&
              has(prefixes, "layout.break_points(") && !has(prefixes, "layout_grid(") &&
              has(read("src/ui/element_grid_fragment_flow.cpp"), "plan.prepare_prefixes(") &&
              has(suite, "grid_fragment_avoid_test.cpp") && has(suite, "grid_fragment_avoid_peers_test.cpp"),
          "Avoidance lookahead must use the captured child's real break opportunities");
  require(has(cuts, "FragmentCuts::choose(") && !has(cuts, "layout_grid(") &&
              has(read("src/ui/element_grid_fragments.cpp"), "cuts.choose(") &&
              has(read("src/ui/element_grid_fragment_blocks.cpp"), "leaf.line_boxes") &&
              has(suite, "grid_fragment_stack_edges_test.cpp") &&
              has(suite, "grid_fragment_lines_test.cpp") && has(suite, "grid_line_break_wpt_test.cpp") &&
              !has(read("tests/ui/grid_line_break_wpt_test.cpp"), ".before="),
          "The clip planner, not an adapter's forced break, must choose atomic line boundaries");
}
} // namespace framework_checks
