#pragma once

#include "../framework_fixes_checks.hpp"
#include "subgrid_gutter_checks.hpp"

namespace framework_checks {

inline void check_grid_subgrid_feedback() {
  check_grid_subgrid_gutters();
  check_limits({
    {"tests/architecture/grid/subgrid_feedback_checks.hpp", 25},
    {"tests/ui/grid_subgrid_feedback_test.cpp", 105},
    {"src/ui/element_grid_subgrid_feedback.cpp", 70},
  });
  const auto feedback = read("src/ui/element_grid_subgrid_feedback.cpp");
  require(has(feedback, "Layout::fit_projection(") && has(feedback, "void restart_columns(") &&
              has(read("src/ui/element_grid_orthogonal.cpp"), "restart_columns(") &&
              has(read("src/ui/element_grid_subgrid.cpp"), "nested.fit_projection(") &&
              has(read("tests/ui/mcpp.toml"), "grid_subgrid_feedback_test.cpp"),
          "the ancestor controls first estimates and feedback through rotated subgrids");
}

} // namespace framework_checks
