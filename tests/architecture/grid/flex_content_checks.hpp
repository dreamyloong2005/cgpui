#pragma once
#include "../framework_fixes_checks.hpp"

namespace framework_checks {
inline void check_grid_flex_content() {
  check_limits({
    {"tests/architecture/grid/flex_content_checks.hpp", 30},
    {"src/ui/element_grid_subject_flex.cpp", 45}, {"tests/ui/grid_flex_subject_test.cpp", 95},
    {"src/ui/element_flex_root_box_internal.hpp", 20},
    {"src/ui/element_flex_root_box.cpp", 45},
    {"tests/ui/grid_flex_content_baseline_test.cpp", 100},
  });
  const auto flex = read("src/ui/element_grid_subject_flex.cpp");
  require(has(read("src/ui/element_grid_subject.cpp"), "merge_flex(node)") &&
              has(flex, "SubjectStyle::merge_flex(") && has(flex, "flex->css_style()") &&
              !has(flex, "set_grid_placement(") && has(read("tests/ui/mcpp.toml"), "grid_flex_subject_test.cpp"),
          "CSS Flex subjects supply current writing mode without mutation or duplicated placement");
  const auto sizing = read("src/ui/element_flex_root_box.cpp");
  const auto layout = read("src/ui/element_flex_css.cpp");
  require(has(read("src/ui/element_grid_content_baseline.cpp"), "parent.flex_baseline_padding") &&
              has(sizing, "input.parent_tracks->flex_baseline_padding") &&
              has(sizing, "resolve_edges(padding,") && !has(sizing, "set_box_style(") &&
              has(layout, "root_box(root, input, main, cross)") &&
              has(layout, "establish_block(ctx, root, ancestor, padding)") &&
              !has(read("src/ui/element_flex_containing_block.cpp"), "resolve_edges(padding,") &&
              has(read("tests/ui/mcpp.toml"), "grid_flex_content_baseline_test.cpp"),
          "Grid baseline padding must enter Flex sizing and descendant placement exactly once");
}
} // namespace framework_checks
