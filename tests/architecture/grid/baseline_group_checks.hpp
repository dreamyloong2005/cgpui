#pragma once
#include "../framework_fixes_checks.hpp"
#include "subject_checks.hpp"
#include "baseline_gap_checks.hpp"
namespace framework_checks {
inline void check_grid_baseline_groups() {
  check_grid_subject_style();
  check_grid_baseline_gaps();
  check_limits({
    {"tests/architecture/grid/baseline_group_checks.hpp", 42},
    {"src/ui/element_grid_baseline_limits.cpp", 80},
    {"src/ui/element_grid_baseline_limits_internal.hpp", 20},
    {"src/ui/element_grid_baseline_group.cpp", 90},
    {"src/ui/element_grid_baseline_group_internal.hpp", 28},
    {"tests/ui/grid_percentage_baseline_limits_test.cpp", 115},
    {"tests/ui/grid_baseline_safety_test.cpp", 135},
    {"tests/ui/grid_baseline_distribution_test.cpp", 90},
  });
  const auto tests = read("tests/ui/mcpp.toml");
  const auto passes = read("src/ui/element_grid_baselines.cpp");
  const auto space = read("src/ui/element_grid_baseline_space.cpp");
  const auto groups = read("src/ui/element_grid_baseline_group.cpp");
  require(has(passes, "classify_baseline_limits(items, width)") &&
              has(space, "needs_baseline_limit_probe(c, axis, width)") &&
              has(space, "resolve_baseline_extent(c, axis") &&
              has(read("src/ui/element_grid_baseline_limits.cpp"), "percentage_baseline_limits(") &&
              has(tests, "grid_percentage_baseline_limits_test.cpp"),
          "Percentage baseline cycles must use the intrinsic track functions and resolved item limits");
  require(has(passes, "baseline_groups(saved,") && has(groups, "allocated->length(c.range)") &&
              has(groups, "BaselineGroup::target()") && has(groups, "group.constrain_end(") &&
              has(read("src/ui/element_grid_lane_baselines.cpp"), "group.constrain_end(") &&
              has(read("src/ui/element_grid_subgrid_edges.cpp"), "c.baseline_extent += inset") &&
              has(tests, "grid_baseline_safety_test.cpp"),
          "Final group alignment respects each projected margin box and its own allocated area");
  require(has(read("src/ui/element_grid_template.cpp"), "distribution(t, columns, parent)") &&
              has(read("src/ui/grid_css_alignment.cpp"), "if (in.take(\"normal\")) return A::normal") &&
              has(tests, "grid_baseline_distribution_test.cpp"),
          "Only used alignment can resolve normal against the parent Grid's baseline preference");
}

} // namespace framework_checks
