#pragma once

#include "../framework_fixes_checks.hpp"
#include "overflow_checks.hpp"
#include "percent_checks.hpp"
#include "scroll_matrix_ink_checks.hpp"
#include "scroll_text_ink_checks.hpp"

namespace framework_checks {

inline void check_flex_scroll_adapters() {
  check_flex_overflow();
  check_flex_percentages();
  check_flex_scroll_matrix_ink();
  check_flex_scroll_text_ink();
  check_limits({
    {"src/ui/element_flex_gutter.cpp", 42},
    {"src/ui/element_flex_gutter_internal.hpp", 16},
    {"tests/ui/flex_scroll_gutter_cases.hpp", 55},
    {"scripts/dev/flex_wpt_support/flow_scroll.py", 60},
    {"scripts/dev/flex_wpt_support/flow_scroll_boxes.py", 100},
    {"scripts/dev/flex_wpt_support/flow_scroll_source.py", 95},
    {"scripts/dev/flex_wpt_support/flow_scroll_axes.py", 95},
    {"scripts/dev/flex_wpt_support/flow_scroll_content.py", 90},
    {"scripts/dev/flex_wpt_support/flow_scroll_dynamic.py", 115},
    {"scripts/dev/flex_wpt_support/flow_scroll_fixed.py", 105},
    {"scripts/dev/flex_wpt_support/scroll_fixed_ink_source.py", 60},
    {"scripts/dev/flex_wpt_support/scroll_cross_ink.py", 65},
    {"scripts/dev/flex_wpt_support/scroll_fixed_ink_control.py", 75},
    {"scripts/dev/flex_wpt_support/scroll_fixed_ink.py", 55},
    {"tests/ci/flex_wpt_scroll_fixed_ink_test.py", 90},
    {"scripts/dev/flex_wpt_support/flow_scroll_matrix.py", 115},
    {"scripts/dev/flex_wpt_support/flow_scroll_script.py", 100},
    {"tests/ci/flex_wpt_flow_scroll_test.py", 105},
    {"tests/ci/flex_wpt_flow_scroll_matrix_test.py", 90},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto input = read(dir + "flow_scroll_boxes.py");
  const auto commands = read(dir + "scroll_fixed_ink_source.py");
  const auto fixed = read(dir + "scroll_fixed_ink.py");
  require(has(commands, "paint observed ") && !has(commands, "expected") && !has(commands, "scroll_fixed_controls") &&
              has(fixed, "compare_boxes(case, layouts)") && has(fixed, "flows_ink._observe(trees,") &&
              has(commands, "scenes(case)") && has(commands, "relayout ") &&
              has(fixed, "control.compose(") && !has(read(dir + "scroll_fixed_ink_control.py"), "protocol") &&
              has(fixed, "scroll_cross_ink.remove_underlay(") && has(commands, "absolute=True") &&
              has(read("src/ui/element_flex_scroll.cpp"), "BlockClip::client(") &&
              has(read("src/ui/element_flex_clip.cpp"), "client(style, border.size, gutters)"),
          "observe live scroll paint separately and share physical client area with clipping and hits");
  require(has(read("src/ui/element_flex_css.cpp"), "reserve_gutter(primary") &&
              has(read(dir + "evaluate.py"), "flow_scroll.collect(") &&
              has(input, "scrollable_") && !has(input, "_reference(") &&
              has(read(dir + "flow_scroll_matrix.py"), "_reference(control, delta)") &&
              !has(read(dir + "flow_scroll_script.py"), "getBoundingClientRect"),
          "reserve physical gutters and derive independent controls without browser geometry");
}

} // namespace framework_checks
