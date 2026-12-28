#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_fragment_context() {
  check_limits({
    {"src/ui/element_flex_fragment_context_internal.hpp", 25},
    {"src/ui/element_flex_fragment_context.cpp", 55},
    {"tests/ui/flex_fragment_opposed.hpp", 100},
    {"tests/ui/flex_fragment_opposed_row.hpp", 90},
    {"tests/ui/flex_fragment_nested_overlap.hpp", 85},
    {"tests/ui/flex_fragment_nested_start.hpp", 85},
    {"tests/architecture/flex/fragment_context_checks.hpp", 35},
  });
  const auto context = read("src/ui/element_flex_fragment_context.cpp");
  const auto cases = read("tests/ui/flex_fragment_nested_parallel.hpp");
  const auto plan = read("src/ui/element_flex_breaks.cpp"), flow = read("src/ui/element_flex_fragment_flow.cpp");
  require(has(read("src/ui/element_flex_fragment_rows.cpp"), "item.nested_after") &&
              has(read("src/ui/element_flex_fragment_nested.cpp"), "run.first_offset") &&
              !has(read("src/ui/element_flex_fragment_parallel.cpp"), "item.nested_after") &&
              has(cases, "nested_starts()") && has(cases, "nested_overlaps()"),
          "place nested overlaps in fragment offsets and row advancement without trimming their paint");
  require(has(plan, "opposed(layout, *groups,") && has(flow, "FragmentContext::plan(root,") &&
              has(context, "source.border_end") && has(context, "cut.gutter") &&
              !has(context, "PaintList") && !has(context, "offset_layout(") &&
              has(read("src/ui/element_flex_fragment_nested.cpp"), "host, reverse)") &&
              has(cases, "opposed_flows()") && has(cases, "opposed_rows()") &&
              !has(read("include/cgpui/ui/element_layout_nodes.hpp"), "fragment_context_internal"),
          "map the logical child slots and cuts into the fragmentation root before splitting runs");
}

} // namespace framework_checks
