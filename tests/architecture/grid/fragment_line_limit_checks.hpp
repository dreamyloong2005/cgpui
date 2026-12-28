#pragma once
#include "../framework_fixes_checks.hpp"

namespace framework_checks {
inline void check_grid_fragment_line_limits() {
  check_limits({
    {"tests/architecture/grid/fragment_line_limit_checks.hpp", 35},
    {"src/ui/element_grid_fragment_lines.cpp", 50},
    {"tests/ui/grid_fragment_line_limits_test.cpp", 90},
    {"tests/ui/grid_wrap_break_wpt_test.cpp", 150},
  });
  const auto suite = read("tests/ui/mcpp.toml");
  const auto cuts = read("src/ui/element_grid_fragment_cuts.cpp");
  const auto replay = read("tests/ui/grid_wrap_break_wpt_test.cpp");
  require(has(read("src/ui/element_grid_snapshot.cpp"), "container_breaks.inherit_lines(") &&
              has(read("src/ui/element_grid_fragment_blocks.cpp"), "container_breaks.inherit_lines(") &&
              has(read("src/ui/element_grid_fragment_lines.cpp"), "FragmentTrackPlan::prepare_lines(") &&
              has(read("src/ui/element_grid_fragment_prefixes.cpp"), "prepare_lines(") &&
              has(cuts, "rules.widows") && has(cuts, "rules.orphans") &&
              has(suite, "grid_fragment_line_limits_test.cpp"),
          "Inherited line counts must reach the track planner and the actual class B cuts");
  require(has(suite, "grid_wrap_break_wpt_test.cpp") && has(replay, "layout_grid_fragment_flow(") &&
              has(replay, "item.paint(ink)") && has(replay, "grid_wpt::clipped_fill(") &&
              has(replay, "flow->background_fills") && !has(replay, ".before="),
          "Compare natural line continuations, stretched peers and fixed trailing rows");
}
} // namespace framework_checks
