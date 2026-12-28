#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_grid_fragment_spans() {
  check_limits({
    {"tests/architecture/grid/fragment_span_checks.hpp", 30},
    {"src/ui/element_grid_fragment_spans_internal.hpp", 30},
    {"src/ui/element_grid_fragment_spans.cpp", 80},
    {"src/ui/element_grid_fragment_projection.cpp", 100},
    {"src/ui/element_grid_fragment_allocation_internal.hpp", 30},
    {"tests/ui/grid_fragment_fraction_test.cpp", 70},
    {"tests/ui/grid_fragment_span_test.cpp", 110},
  });
  const auto spans = read("src/ui/element_grid_fragment_spans.cpp");
  const auto projection = read("src/ui/element_grid_fragment_projection.cpp");
  require(has(read("src/ui/element_grid_fragment_position.cpp"), "spans.slice(") &&
              has(read("src/ui/element_grid_fragment_flow.cpp"), "spans.cuts.push_back(") &&
              has(read("src/ui/element_grid_alignment.cpp"), "breaks.record(") &&
              has(spans, "FragmentSpans::slice(") && !has(spans, "layout_grid(") &&
              has(spans, "return nested(axis,") && has(projection, "FragmentSpans::nested(") &&
              has(projection, "child.break_points(") && !has(projection, "layout_grid(") &&
              has(read("tests/ui/mcpp.toml"), "grid_fragment_span_test.cpp"),
          "Spanning item clips must reuse parent cut destinations and final layout geometry");
}

} // namespace framework_checks
