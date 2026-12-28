#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_sizing_ink() {
  check_limits({
    {"scripts/dev/flex_wpt_support/sizing_ink.py", 75},
    {"scripts/dev/flex_wpt_support/sizing_ink_style.py", 65},
    {"scripts/dev/flex_wpt_support/sizing_ink_source.py", 55},
    {"scripts/dev/flex_wpt_support/sizing_ink_control.py", 80},
    {"scripts/dev/flex_wpt_support/sizing_ink_stream.py", 95},
    {"scripts/dev/flex_wpt_support/sizing_ink_rings.py", 70},
    {"tests/ui/flex_wpt_sizing_ink.hpp", 115},
    {"tests/ci/flex_wpt_flow_sizing_ink_test.py", 90},
  });
  const std::string dir = "scripts/dev/flex_wpt_support/";
  const auto query = read(dir + "sizing_ink_source.py");
  const auto compare = read(dir + "sizing_ink.py");
  const auto control = read(dir + "sizing_ink_control.py");
  const auto capture = read("tests/ui/flex_wpt_sizing_ink.hpp");
  require(has(query, "panel sizing ") && has(query, "_word(node, word, request)") &&
              !has(query, "sizing_controls") && !has(query, "expected") &&
              has(compare, "compare_boxes(case, frames)") && has(compare, "data == expected") &&
              has(control, "self_ink_text.labels(") && has(control, "sizing_ink_rings.control(") &&
              !has(control, "protocol") && !has(control, "sizing_ink_rings.native(") &&
              has(capture, "tree->paint(list)") && has(capture, "grid_wpt::paint_glyphs(") &&
              has(capture, "row.layout_bounds()") &&
              has(read("tests/ui/flex_wpt_panel_dispatch.hpp"), "sizing_panel(in)"),
          "preserve the native sizing and overflow panels separately from the match-page controls");
}

} // namespace framework_checks
