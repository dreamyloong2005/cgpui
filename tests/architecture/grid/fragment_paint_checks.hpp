#pragma once

#include "../framework_fixes_checks.hpp"
#include "fragment_viewport_checks.hpp"
#include "fragment_decoration_checks.hpp"
#include "fragment_host_checks.hpp"
#include "fragment_column_checks.hpp"

namespace framework_checks {
inline void check_grid_fragment_paint() {
  check_grid_fragment_viewport();
  check_grid_fragment_decoration();
  check_grid_fragment_host();
  check_grid_fragment_columns();
  check_limits({
    {"tests/architecture/grid/fragment_paint_checks.hpp", 40},
    {"tests/ui/grid_fragment_wpt_panels.hpp", 45},
    {"tests/ui/grid_fragment_wpt_nested.hpp", 55},
    {"tests/ui/grid_container_break_wpt_test.cpp", 150},
    {"tests/ui/grid_fragment_overflow_test.cpp", 90},
  });
  const auto suite = read("tests/ui/mcpp.toml");
  const auto item = read("tests/ui/grid_fragment_wpt_test.cpp");
  const auto root = read("tests/ui/grid_container_break_wpt_test.cpp");
  require(has(suite, "grid_fragment_overflow_test.cpp") &&
              has(suite, "grid_container_break_wpt_test.cpp") &&
              has(item, "grid_fragment_wpt_panels.hpp") && has(item, "grid_fragment_wpt_nested.hpp") &&
              has(item, "ink.push_clip(s.clip)") && has(item, "grid_wpt::clipped_fill(") &&
              has(root, "state.fragments(") && has(root, "state.break_points(") &&
              has(root, "grid_wpt::clipped_fill(") && !has(root, "layout_grid_fragment_flow("),
          "Compare native item paint including margins separately from clipped Grid container paint");
}
} // namespace framework_checks
