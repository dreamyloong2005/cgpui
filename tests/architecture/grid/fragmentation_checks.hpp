#pragma once
#include "../framework_fixes_checks.hpp"
#include "fragment_flow_checks.hpp"
#include "fragment_span_checks.hpp"
#include "fragment_track_checks.hpp"
#include "fragment_side_checks.hpp"
namespace framework_checks {

inline void check_grid_fragmentation() {
  check_grid_fragment_flow();
  check_grid_fragment_spans();
  check_grid_fragment_tracks();
  check_grid_fragment_sides();
  check_limits({
    {"tests/architecture/grid/fragmentation_checks.hpp", 45},
    {"src/ui/element_grid_fragment_position.cpp", 65},
    {"src/ui/element_grid_fragment_position_internal.hpp", 20},
    {"tests/ui/grid_fragment_position_test.cpp", 80},
    {"src/ui/element_grid_breaks.cpp", 60},
    {"src/ui/element_grid_breaks_internal.hpp", 12},
    {"src/ui/element_grid_break_propagation.cpp", 80},
    {"src/ui/element_grid_break_propagation_internal.hpp", 25},
    {"src/ui/element_grid_fragments.cpp", 95},
    {"tests/ui/grid_fragment_breaks_test.cpp", 100},
    {"tests/ui/grid_fragment_nested_test.cpp", 100},
    {"tests/ui/grid_fragmentation_test.cpp", 90},
  });
  const auto breaks = read("src/ui/element_grid_breaks.cpp");
  const auto alignment = read("src/ui/element_grid_alignment.cpp");
  const auto propagation = read("src/ui/element_grid_break_propagation.cpp");
  require(has(read("include/cgpui/ui/grid_layout.hpp"), "GridBreaks container_breaks") &&
              has(read("src/ui/element_grid_snapshot.cpp"), "root_.grid_placement().breaks") &&
              has(breaks, "grid_detail::avoid_inside(") &&
              has(read("src/ui/element_grid_fragments.cpp"), "grid_detail::avoid_inside(") &&
              has(read("tests/ui/mcpp.toml"), "grid_fragment_breaks_test.cpp"),
          "Grid class A and C breaks must share container avoidance in the selected context");
  require(has(alignment, "BreakCapture breaks(") && has(alignment, "breaks.propagate()") &&
              !has(alignment, "item_breaks.push_back(") && has(propagation, "BreakCapture::propagate(") &&
              has(propagation, "item_breaks.push_back(") && has(breaks, "GridBreakAxis::columns") &&
              has(read("tests/ui/mcpp.toml"), "grid_fragment_nested_test.cpp"),
          "Nested Grid break propagation belongs to the final layout, not the measurement probes");
}

} // namespace framework_checks
