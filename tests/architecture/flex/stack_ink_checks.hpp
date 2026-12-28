#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_stack_ink() {
  check_limits({
    {"tests/architecture/flex/stack_ink_checks.hpp", 45},
    {"tests/ui/flex_wpt_stack_ink.hpp", 35},
    {"scripts/dev/flex_wpt_support/stack_ink_source.py", 20},
    {"scripts/dev/flex_wpt_support/stack_ink_control.py", 50},
    {"scripts/dev/flex_wpt_support/stack_ink_clip.py", 40},
    {"scripts/dev/flex_wpt_support/stack_ink_evidence.py", 60},
    {"scripts/dev/flex_wpt_support/stack_ink.py", 75},
    {"tests/ci/flex_wpt_stack_ink_test.py", 100},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto native = read("tests/ui/flex_wpt_stack_ink.hpp");
  const auto source = read(dir + "stack_ink_source.py");
  const auto control = read(dir + "stack_ink_control.py");
  const auto ink = read(dir + "stack_ink.py");
  const auto stack = read(dir + "flow_stack.py");
  require(has(read("tests/ui/flex_wpt_stack.hpp"), "stack_ink(out, list,") &&
              has(native, "visual_detail::stream(") && has(native, "resolve_clip_stack_scissor(") &&
              has(native, "grid_wpt::paint_glyphs(") && has(stack, "stack_ink_source.atlases(") &&
              has(source, "panel glyph ") && !has(source, "expected") && !has(source, "control") &&
              has(read(dir + "flow_stack_text.py"), "**_run(a, face, em)") && !has(native, "expected"),
          "capture actual native stack order and coverage separately from unpositioned source words");
  require(has(stack, "stack_ink.compare(case, answers, compare_layout)") && has(ink, "compare_layout(case,") &&
              has(ink, "visual_pixels.render(view, stream)") && has(ink, "stack_ink_control.paint(") &&
              has(ink, "unclipped=full") && has(control, "row_ink_atlas.word(") && !has(control, "protocol") &&
              has(read(dir + "stack_ink_clip.py"), "table_ink_glyphs.label(") &&
              has(read(dir + "panel_evidence.py"), "stack_ink_evidence.complete("),
          "preserve command checks and compare full runs as well as the visible clipped content");
}

} // namespace framework_checks
