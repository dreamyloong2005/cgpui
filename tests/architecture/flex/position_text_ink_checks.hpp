#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_position_text_ink() {
  check_limits({
    {"tests/architecture/flex/position_text_ink_checks.hpp", 45},
    {"tests/ci/flex_wpt_position_text_ink_test.py", 95},
    {"tests/ui/flex_wpt_position_history.hpp", 70},
    {"scripts/dev/flex_wpt_support/position_text_ink.py", 45},
    {"scripts/dev/flex_wpt_support/position_text_source.py", 30},
    {"scripts/dev/flex_wpt_support/position_text_control.py", 65},
    {"scripts/dev/flex_wpt_support/position_text_viewport.py", 50},
    {"scripts/dev/flex_wpt_support/position_history_ink.py", 40},
    {"scripts/dev/flex_wpt_support/position_text_evidence.py", 55},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto source = read(dir + "position_text_source.py");
  const auto control = read(dir + "position_text_control.py");
  const auto ink = read(dir + "position_text_ink.py");
  const auto history = read("tests/ui/flex_wpt_position_history.hpp");
  require(has(source, "self_ink_source.requests(") && !has(source, "position_controls") &&
              !has(source, "expected") && has(ink, "position_pixels.compare(case, frames)") &&
              has(ink, "floats_ink_viewport.capture(") && has(control, "self_ink_text.labels(") &&
              !has(control, "protocol") && !has(control, "layout_bounds") &&
              has(read(dir + "position_text_viewport.py"), "table_ink_glyphs.label("),
          "clip real masks and place isolated control words without reference positions in the subject");
  require(has(history, "tree->layout(initial)") && has(history, "update_node(") &&
              has(history, "flex_scroll_metrics(") && has(history, "tree->paint(list)") &&
              has(history, "visual_detail::stream(") && !has(history, "expected") &&
              has(read(dir + "position_history_ink.py"), "visual_pixels.render(view, stream)") &&
              has(read(dir + "reference_evidence.py"), "position_text_evidence.complete("),
          "paint retained native scroll ranges against the explicit scroll reference after mutation");
}

} // namespace framework_checks
