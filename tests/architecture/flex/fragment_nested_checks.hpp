#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_fragment_nested() {
  check_limits({
    {"include/cgpui/ui/flex_breakpoint.hpp", 20},
    {"src/ui/element_flex_break_parallel.cpp", 45},
    {"src/ui/element_flex_fragment_nested_internal.hpp", 22},
    {"src/ui/element_flex_fragment_nested.cpp", 80},
    {"src/ui/element_flex_fragment_envelope_internal.hpp", 20},
    {"src/ui/element_flex_fragment_envelope.cpp", 55},
    {"tests/ui/flex_fragment_nested_parallel.hpp", 90},
    {"tests/ui/flex_fragment_nested_edges.hpp", 85},
    {"tests/ui/flex_fragment_nested_row.hpp", 80},
    {"tests/ui/flex_fragment_nested_wrap.hpp", 80},
    {"tests/architecture/flex/fragment_nested_checks.hpp", 42},
  });
  const auto cuts = read("src/ui/element_flex_break_parallel.cpp");
  const auto join = read("src/ui/element_flex_fragment_nested.cpp");
  const auto paint = read("src/ui/element_flex_fragment_parallel.cpp");
  const auto tests = read("tests/ui/flex_fragment_paint_test.cpp");
  require(has(read("include/cgpui/ui/flex_breaks.hpp"), "cgpui/ui/flex_breakpoint.hpp") &&
              has(read("src/ui/element_flex_breaks.cpp"), "project_rows(plan.column_rows[") &&
              has(read("src/ui/element_flex_fragment_flow.cpp"), "fragment_rows(root, local,") &&
              has(tests, "nested_wraps()") && has(cuts, "groups.parallel") && has(cuts, "groups.interior") &&
              has(read("src/ui/element_flex_break_bands.cpp"), "independent_flow(") &&
              has(read("src/ui/element_flex_fragment_rows.cpp"), "nested_fragments(") &&
              has(join, "flex_fragment_flow(child,") && has(join, "sub.first_page") &&
              has(join, "sub.first_offset") && !has(join, "PaintList") &&
              has(paint, "target.inside(") && has(paint, "*nested->nested") &&
              has(paint, "fragment_envelope(") && has(paint, "BlockClip::descendants(style, border,") &&
              !has(read("src/ui/element_flex_fragment_envelope.cpp"), "PaintList") &&
              !has(paint, "flex_fragment_flow(") && has(tests, "nested_parallel()") &&
              has(tests, "nested_row(") && has(tests, "nested_edges()") && has(join, "item.nested_after"),
          "nest parallel continuations without flattening sibling cuts or rerunning layout during drawing");
}

} // namespace framework_checks
