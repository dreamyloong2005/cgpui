#pragma once
#include "../framework_fixes_checks.hpp"
#include "flex_content_checks.hpp"
namespace framework_checks {
inline void check_grid_subject_style() {
  check_grid_flex_content();
  check_limits({
    {"tests/architecture/grid/subject_checks.hpp", 30},
    {"src/ui/element_grid_subject_internal.hpp", 22}, {"src/ui/element_grid_subject.cpp", 70},
    {"src/ui/element_grid_parent.cpp", 45}, {"src/ui/element_flex_grid_distribution.cpp", 40},
    {"tests/ui/grid_flex_distribution_test.cpp", 105}, {"tests/ui/grid_baseline_nested_test.cpp", 100},
    {"tests/ui/grid_baseline_orthogonal_groups_test.cpp", 65},
  });
  const auto subject = read("src/ui/element_grid_subject.cpp");
  require(has(subject, "SubjectStyle::SubjectStyle(const Element&") &&
              has(subject, "grid->grid_template()") && has(subject, "GridAlign alignment(") &&
              has(subject, "bool reversed_baseline(") &&
              has(read("src/ui/element_grid_lane_tracks.cpp"), "lane_placement(child)") &&
              has(read("src/ui/element_grid_content_baseline.cpp"), "SubjectStyle p(e)") &&
              has(read("src/ui/element_grid_baseline_metrics.cpp"), "SubjectStyle placement(item)") &&
              has(read("src/ui/element_grid_parent.cpp"), "parent->baseline_fallback[width]") &&
              has(read("src/ui/element_grid_template.cpp"), "distribution_baseline(parent,") &&
              has(read("src/ui/element_flex_grid_distribution.cpp"), "distribution_baseline(parent,") &&
              has(read("tests/ui/mcpp.toml"), "grid_flex_distribution_test.cpp") &&
              has(read("tests/ui/mcpp.toml"), "grid_baseline_orthogonal_groups_test.cpp") &&
              has(read("tests/ui/mcpp.toml"), "grid_baseline_nested_test.cpp"),
          "Nested Grids must expose their current subject style without changing authored placement");
}
} // namespace framework_checks
