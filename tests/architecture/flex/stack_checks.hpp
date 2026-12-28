#pragma once

#include "../framework_fixes_checks.hpp"
#include "stack_ink_checks.hpp"

namespace framework_checks {

inline void check_flex_stack() {
  check_flex_stack_ink();
  check_limits({
    {"src/ui/element_flex_block_layers.cpp", 60},
    {"tests/ui/flex_wpt_stack.hpp", 100},
    {"tests/ui/flex_wpt_stack_boxes.hpp", 70},
    {"tests/ui/flex_wpt_list.hpp", 65},
    {"scripts/dev/flex_wpt_support/flow_list.py", 85},
    {"scripts/dev/flex_wpt_support/flow_list_source.py", 120},
    {"tests/ci/flex_wpt_list_test.py", 90},
    {"scripts/dev/flex_wpt_support/flow_stack.py", 95},
    {"scripts/dev/flex_wpt_support/flow_stack_source.py", 115},
    {"scripts/dev/flex_wpt_support/flow_stack_siblings.py", 70},
    {"scripts/dev/flex_wpt_support/flow_stack_text.py", 120},
    {"scripts/dev/flex_wpt_support/flow_stack_text_clip.py", 115},
    {"scripts/dev/flex_wpt_support/flow_stack_transition.py", 90},
    {"tests/ci/flex_wpt_stack_test.py", 120},
  });
  const auto stack = read("tests/ui/flex_wpt_stack.hpp");
  require(has(stack, "tree->paint(list)") && has(stack, "cmd.text.content") &&
              has(stack, "original.layout(input)") && !has(stack, "expected") &&
              has(read("src/ui/element_style_paint.cpp"), "flex_detail::Layers") &&
              has(read("src/ui/element_style_nodes.cpp"), "flex_detail::Layers"),
          "observe native stack order and reuse the same scope for hit testing");
  const auto adapter = read("scripts/dev/flex_wpt_support/flow_stack.py");
  const auto lists = read("tests/ui/flex_wpt_list.hpp");
  const auto source = read("scripts/dev/flex_wpt_support/flow_list_source.py");
  require(has(adapter, "flow_list.collect(") && has(lists, "flex_computed_value(") &&
              has(lists, "DocumentBlock") && has(source, "local_pair(") && has(source, "first_line") &&
              has(read("src/ui/flex_css.cpp"), "rule.first_line") && !has(source, "getBoundingClientRect"),
          "select the native list formatter from CSS and test pseudo-element applicability");
  const auto clipped = read("scripts/dev/flex_wpt_support/flow_stack_text_clip.py");
  require(has(stack, "cmd.clip_rect") && has(stack, "cmd.text.font.weight") &&
              has(clipped, "text_anonymous") && has(clipped, "measure_text=True") &&
              has(clipped, "local_pair(") && !has(clipped, "getBoundingClientRect"),
          "compare unabridged native labels with independent runs and real clip rectangles");
  require(has(adapter, "compare_ink(") && !has(adapter, "computed_styles(") &&
              !has(read("scripts/dev/flex_wpt_support/flow_stack_text.py"), "getBoundingClientRect"),
          "stack controls must not import browser geometry");
}

} // namespace framework_checks
