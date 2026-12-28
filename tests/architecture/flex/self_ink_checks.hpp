#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_self_ink() {
  check_limits({
    {"tests/architecture/flex/self_ink_checks.hpp", 45},
    {"tests/ui/flex_wpt_self_ink.hpp", 95},
    {"tests/ci/flex_wpt_self_ink_test.py", 105},
    {"scripts/dev/flex_wpt_support/self_ink.py", 70},
    {"scripts/dev/flex_wpt_support/self_ink_plan.py", 100},
    {"scripts/dev/flex_wpt_support/self_ink_source.py", 55},
    {"scripts/dev/flex_wpt_support/self_ink_stream.py", 95},
    {"scripts/dev/flex_wpt_support/self_ink_strokes.py", 70},
    {"scripts/dev/flex_wpt_support/self_ink_text.py", 75},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto host = read("tests/ui/flex_wpt_self_ink.hpp");
  const auto inputs = read(dir + "self_ink_source.py");
  const auto ink = read(dir + "self_ink.py");
  require(has(host, "tree->paint(list)") && has(host, "grid_wpt::draw_label(") &&
              has(host, "visual_detail::stream(") && !has(host, "expected") &&
              has(inputs, "panel self ") && has(inputs, "panel glyph ") &&
              !has(inputs, "expected") && !has(inputs, "self_controls"),
          "observe live self-alignment paint without sending controls to the layout engine");
  require(has(ink, "compare_boxes(case, frames)") && has(ink, "result[\"control\"]") &&
              has(ink, "ink.reference(") && has(ink, "ink.actual(") &&
              has(read(dir + "self_ink_text.py"), "word(atlas,") &&
              !has(read(dir + "self_ink_text.py"), "protocol"),
          "compare positioned control words separately while retaining the original geometry checks");
}

} // namespace framework_checks
