#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_floats_ink() {
  check_limits({
    {"tests/architecture/flex/floats_ink_checks.hpp", 40},
    {"scripts/dev/flex_wpt_support/floats_ink_source.py", 55},
    {"scripts/dev/flex_wpt_support/floats_ink_control.py", 40},
    {"scripts/dev/flex_wpt_support/floats_ink_viewport.py", 50},
    {"scripts/dev/flex_wpt_support/floats_ink.py", 60},
    {"tests/ci/flex_wpt_floats_ink_test.py", 100},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto source = read(dir + "floats_ink_source.py");
  const auto control = read(dir + "floats_ink_control.py");
  const auto compare = read(dir + "floats_ink.py");
  const auto view = read(dir + "floats_ink_viewport.py");
  require(has(read(dir + "flow_float.py"), "floats_ink_control.context(") &&
              has(read(dir + "flow_multiline_columns.py"), "floats_ink_control.columns(") &&
              has(source, "self_ink_source.requests(") && has(source, "panel generated ") &&
              !has(source, "expected") && !has(source, "floats_controls") &&
              has(read("tests/ui/flex_wpt_self_ink.hpp"), "tree->paint(list)") &&
              has(read("tests/ui/flex_wpt_generated_ink.hpp"), "tree->paint(list)"),
          "retain Flex border-box labels and native anonymous paint without reference positions");
  require(has(compare, "compare_boxes(case, frames)") && has(compare, "floats_ink_control.paint(") &&
              has(compare, "self_ink_stream.actual(") && has(compare, "match=actual == target") &&
              has(control, "self_ink_text.labels(") && !has(control, "protocol") &&
              !has(control, "getBoundingClientRect") && has(view, "self_ink_stream.image(") &&
              has(view, "_crop(png, info, rise)") && has(view, "unclipped_sha256="),
          "compare independently placed BFC and table ink, capturing failure glyphs before clipping");
}

} // namespace framework_checks
