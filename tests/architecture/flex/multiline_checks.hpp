#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_multiline() {
  check_limits({
    {"scripts/dev/flex_wpt_support/flow_multiline.py", 35},
    {"scripts/dev/flex_wpt_support/flow_multiline_source.py", 95},
    {"scripts/dev/flex_wpt_support/flow_multiline_columns.py", 100},
    {"scripts/dev/flex_wpt_support/flow_multiline_rows.py", 115},
    {"tests/ci/flex_wpt_flow_multiline_test.py", 85},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto source = read(dir + "flow_multiline_source.py");
  const auto rows = read(dir + "flow_multiline_rows.py");
  const auto columns = read(dir + "flow_multiline_columns.py");
  require(has(read(dir + "flows.py"), "flow_multiline.collect(") &&
              has(source, "local_pair(") && has(source, "shrink_to_fit=True") &&
              !has(source, "getBoundingClientRect") && !has(source, "\"expected\"") &&
              has(columns, "compare_ink(") && has(rows, "measure_baseline=True") &&
              has(rows, "observed_labels") && has(rows, "reference_labels"),
          "use independent float/table controls and native multiline label probes");
}

} // namespace framework_checks
