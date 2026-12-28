#pragma once
#include "../framework_fixes_checks.hpp"

namespace framework_checks {
inline void check_grid_fragment_columns() {
  check_limits({
    {"tests/architecture/grid/fragment_column_checks.hpp", 34},
    {"src/ui/element_grid_fragment_columns.cpp", 50},
    {"tests/ui/grid_fragment_column_policy_test.cpp", 100},
    {"tests/ui/grid_column_break_wpt_test.cpp", 145},
    {"tests/ui/grid_parallel_break_wpt_test.cpp", 145},
  });
  const auto suite = read("tests/ui/mcpp.toml");
  const auto column = read("src/ui/element_grid_fragment_columns.cpp");
  const auto parallel = read("tests/ui/grid_parallel_break_wpt_test.cpp");
  const auto forced = read("tests/ui/grid_column_break_wpt_test.cpp");
  require(has(column, "GridFragmentainer::column") && has(column, "containment.contains_size(") &&
              has(read("src/ui/element_grid_fragment_flow.cpp"), "spans.prepare_columns(") &&
              has(suite, "grid_fragment_column_policy_test.cpp"),
          "Only monolithic runs in columns may skip graphical continuations");
  require(has(suite, "grid_column_break_wpt_test.cpp") && has(forced, "layout.break_points(") &&
              has(forced, "paint_grid_fragment_slice(") && has(forced, "grid_wpt::clipped_fill(") &&
              has(suite, "grid_parallel_break_wpt_test.cpp") && has(parallel, "h_pct(200)") &&
              has(parallel, "flow->content_extent") && has(parallel, "paint_grid_fragment_slice(") &&
              has(parallel, "grid_wpt::clipped_fill("),
          "Check fragment source ink and final placements including percentage overflow");
}
} // namespace framework_checks
