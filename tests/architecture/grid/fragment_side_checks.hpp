#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_grid_fragment_sides() {
  check_limits({
    {"tests/architecture/grid/fragment_side_checks.hpp", 45},
    {"include/cgpui/ui/grid_page_sequence.hpp", 35},
    {"src/ui/element_grid_page_sequence_internal.hpp", 30},
    {"src/ui/element_grid_page_sequence.cpp", 65},
    {"src/ui/element_grid_page_sides.cpp", 80},
    {"src/ui/element_grid_break_capture.cpp", 55},
    {"tests/ui/grid_fragment_containment_test.cpp", 100},
    {"tests/ui/grid_fragment_sides_test.cpp", 110},
    {"tests/ui/grid_fragment_side_flow_test.cpp", 100},
  });
  const auto api = read("include/cgpui/ui/grid_page_sequence.hpp");
  const auto suite = read("tests/ui/mcpp.toml");
  require(has(api, "struct GridPageSequence") && !has(api, "_internal.hpp") &&
              has(read("include/cgpui/ui/grid_fragment_flow.hpp"), "grid_fragment_context.hpp") &&
              has(read("include/cgpui/ui/grid_fragment_context.hpp"), "GridPageSequence sequence") &&
              has(read("src/ui/element_grid_page_sides.cpp"), "PageSides::destination(") &&
              has(read("src/ui/element_grid_page_sequence.cpp"), "sides.destination(") &&
              has(read("src/ui/element_grid_fragment_flow.cpp"), "sides.destination(") &&
              has(read("src/ui/element_grid_fragment_items.cpp"), "sides.destination(") &&
              has(read("src/ui/element_grid_fragment_projection.cpp"), "blank_before") &&
              has(suite, "grid_fragment_sides_test.cpp") && has(suite, "grid_fragment_side_flow_test.cpp"),
          "Page progression and side requests must agree across clips, parallel flows and projections");
  require(has(read("src/ui/element_grid_break_capture.cpp"), "void capture_breaks(") &&
              has(read("src/ui/element_grid_break_propagation.cpp"), "containment.layout") &&
              has(suite, "grid_fragment_containment_test.cpp"),
          "Keep authored Grid breaks distinct from contained descendants' requests");
}

} // namespace framework_checks
