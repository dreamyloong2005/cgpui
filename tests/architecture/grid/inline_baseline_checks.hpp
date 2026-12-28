#pragma once
#include "../framework_fixes_checks.hpp"

namespace framework_checks {
inline void check_grid_inline_baseline() {
  check_limits({
    {"tests/architecture/grid/inline_baseline_checks.hpp", 25},
    {"tests/ui/grid_fragment_inline_baseline_test.cpp", 80},
    {"tests/ui/grid_baseline_break_wpt_test.cpp", 125},
  });
  const auto suite = read("tests/ui/mcpp.toml");
  const auto replay = read("tests/ui/grid_baseline_break_wpt_test.cpp");
  require(has(read("src/ui/element_grid_container_baselines.cpp"), "child->flex_item().inline_block") &&
              has(suite, "grid_fragment_inline_baseline_test.cpp") &&
              has(suite, "grid_baseline_break_wpt_test.cpp") && has(replay, "node.block_baseline(") &&
              has(replay, "grid_wpt::clipped_fill(") && has(replay, "layout_grid_fragment_flow("),
          "Check the actual atomic inline baseline in addition to fragmented paint");
}
} // namespace framework_checks
