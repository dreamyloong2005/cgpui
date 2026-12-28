#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_anonymous_ink() {
  check_limits({
    {"tests/ui/flex_wpt_runs_ink.hpp", 55},
    {"scripts/dev/flex_wpt_support/anonymous_ink.py", 40},
    {"tests/ci/flex_wpt_anonymous_ink_test.py", 70},
    {"tests/architecture/flex/anonymous_ink_checks.hpp", 35},
  });
  const auto subject = read("tests/ui/flex_wpt_runs.hpp");
  const auto probes = read("tests/ui/flex_wpt_runs_ink.hpp");
  const auto ink = read("scripts/dev/flex_wpt_support/anonymous_ink.py");
  require(has(subject, "root.paint(list)") && has(subject, "run_probes(out, first, last)") &&
              has(probes, "LabelElement label(") && has(probes, "label.paint(list)") &&
              !has(probes, "FlexElement") && !has(probes, "expected") &&
              has(ink, "anonymous.compare(") && has(ink, "visual_pixels.render(") && !has(ink, "request("),
          "compare native anonymous text paints with separately shaped plain lines after each mutation");
}

} // namespace framework_checks
