#pragma once
#include "../framework_fixes_checks.hpp"

namespace framework_checks {
inline void check_grid_flex_edges() {
  check_limits({
    {"tests/architecture/grid/flex_edges_checks.hpp", 30},
    {"src/ui/element_grid_flex_box_internal.hpp", 25},
    {"src/ui/element_grid_flex_box.cpp", 90},
    {"tests/ui/grid_flex_edges_test.cpp", 115},
  });
  const auto box = read("src/ui/element_grid_flex_box.cpp");
  const auto layout = read("src/ui/element_flex_layout.cpp");
  require(has(box, "resolve_edges(used->padding,") && has(box, "resolve_edges(used->margin,") &&
              has(read("src/ui/element_grid_edges.cpp"), "FlexBox::resolve(") &&
              has(layout, "FlexBox::begin(") && has(layout, "FlexBox::finish(") &&
              has(read("src/ui/element_flex_paint.cpp"), "FlexBox::border(") &&
              has(read("src/ui/element_flex_node.cpp"), "FlexBox::border(") &&
              has(read("tests/ui/mcpp.toml"), "grid_flex_edges_test.cpp") &&
              !has(read("include/cgpui/ui/element_layout_nodes.hpp"), "element_grid_flex_box_internal"),
          "Keep Grid margin-box conversion private, with the same Flex paint and hit rectangle");
}
} // namespace framework_checks
