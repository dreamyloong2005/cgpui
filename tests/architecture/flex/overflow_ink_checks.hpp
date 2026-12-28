#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_overflow_ink() {
  check_limits({
    {"tests/architecture/flex/overflow_ink_checks.hpp", 40},
    {"tests/ui/flex_wpt_overflow_ink.hpp", 85},
    {"tests/ui/flex_wpt_overflow_radial.hpp", 65},
    {"scripts/dev/flex_wpt_support/overflow_ink.py", 60},
    {"scripts/dev/flex_wpt_support/overflow_ink_control.py", 70},
    {"scripts/dev/flex_wpt_support/overflow_ink_source.py", 70},
    {"scripts/dev/flex_wpt_support/overflow_ink_labels.py", 65},
    {"scripts/dev/flex_wpt_support/overflow_ink_radial.py", 65},
    {"tests/ci/flex_wpt_overflow_ink_test.py", 100},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto host = read("tests/ui/flex_wpt_overflow_ink.hpp");
  const auto source = read(dir + "overflow_ink_source.py");
  const auto compare = read(dir + "overflow_ink.py");
  const auto control = read(dir + "overflow_ink_control.py");
  require(has(host, "tree->paint(list)") && has(host, "grid_wpt::paint_glyphs(") &&
              has(host, "fill.clip_rect") && has(host, "overflow_radial(") && !has(host, "expected") &&
              has(source, "_word(node,") && !has(source, "expected") && !has(source, "overflow_controls"),
          "clip native glyphs and radial samples on the actual overflow tree");
  require(has(compare, "compare_boxes(case, layouts)") && has(compare, "flows_ink._observe(") &&
              has(control, "_reverse(css)") && !has(control, "protocol") && !has(control, "layout_bounds") &&
              has(read(dir + "overflow_ink_radial.py"), "hypot(") &&
              has(read(dir + "overflow_ink_labels.py"), "self_ink_text.labels("),
          "keep exact geometry and independently paint the reference scroll corner, margins and text");
}

} // namespace framework_checks
