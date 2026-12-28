#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_scroll_text_ink() {
  check_limits({
    {"tests/architecture/flex/scroll_text_ink_checks.hpp", 40},
    {"tests/ui/flex_wpt_scroll_text_ink.hpp", 85},
    {"scripts/dev/flex_wpt_support/scroll_text_ink_plan.py", 40},
    {"scripts/dev/flex_wpt_support/scroll_text_ink_source.py", 45},
    {"scripts/dev/flex_wpt_support/scroll_text_ink.py", 75},
    {"scripts/dev/flex_wpt_support/scroll_text_ink_control.py", 35},
    {"scripts/dev/flex_wpt_support/scroll_text_ink_stream.py", 75},
    {"scripts/dev/flex_wpt_support/scroll_text_ink_evidence.py", 45},
    {"scripts/dev/flex_wpt_support/panel_run_evidence.py", 50},
    {"tests/ci/flex_wpt_scroll_text_ink_test.py", 95},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto native = read("tests/ui/flex_wpt_scroll_text_ink.hpp");
  const auto requests = read(dir + "scroll_text_ink_source.py");
  const auto compare = read(dir + "scroll_text_ink.py");
  require(has(native, "tree->paint(list)") && has(native, "update_node(") &&
              has(native, "resolve_clip_stack_scissor(") && has(native, "grid_wpt::paint_glyphs(") &&
              has(requests, "relayout_requests.requests(") && !has(requests, "expected") &&
              !has(requests, "scroll_text_controls") && !has(native, "expected"),
          "replay mutations and record native glyphs with their real scissor");
  require(has(compare, "compare_boxes(case, layouts)") && has(compare, "uncut=True") &&
              has(read(dir + "scroll_text_ink_control.py"), "word(next(probes") &&
              !has(read(dir + "scroll_text_ink_control.py"), "protocol"),
          "retain geometry and compare clipped, complete and independently placed glyphs");
}

} // namespace framework_checks
