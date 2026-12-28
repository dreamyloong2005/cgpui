#pragma once

#include "../framework_fixes_checks.hpp"
#include "table_ink_checks.hpp"

namespace framework_checks {

inline void check_flex_flow_table() {
  check_flex_table_ink();
  check_limits({
    {"scripts/dev/flex_wpt_support/flow_table.py", 115},
    {"scripts/dev/flex_wpt_support/flow_table_boxes.py", 125},
    {"scripts/dev/flex_wpt_support/flow_table_source.py", 115},
    {"scripts/dev/flex_wpt_support/flow_table_paint.py", 65},
    {"scripts/dev/flex_wpt_support/flow_table_spans.py", 95},
    {"scripts/dev/flex_wpt_support/flow_table_spans_input.py", 85},
    {"tests/ui/flex_wpt_table_spans.hpp", 105},
    {"tests/ci/flex_wpt_flow_table_spans_test.py", 85},
    {"tests/ci/flex_wpt_flow_table_test.py", 95},
    {"tests/ci/flex_wpt_flow_table_events_test.py", 80},
  });
  const auto input = read("scripts/dev/flex_wpt_support/flow_table_boxes.py");
  const auto compare = read("scripts/dev/flex_wpt_support/flow_table.py");
  const auto spans = read("tests/ui/flex_wpt_table_spans.hpp");
  require(has(spans, "flex.layout(") && has(spans, "cell.flex->place_layout(") &&
              !has(spans, "expected") && !has(spans, "resolve_lengths(") &&
              has(read("scripts/dev/flex_wpt_support/flow_table_spans.py"), "control_ink("),
          "Measure spanning flex cells natively; never feed the independent block control to the host");
  require(has(input, "native_box(") && has(input, "text_fields(") && !has(input, "expected") &&
              has(compare, "flow_table_source.document(") && has(compare, "compare_ink(") &&
              has(read("scripts/dev/flex_wpt_support/flows.py"), "flow_table.collect("),
          "Table controls need independent source parsing and native measurements");
}

} // namespace framework_checks
