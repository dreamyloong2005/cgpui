#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_label_flow_ink() {
  check_limits({
    {"tests/architecture/flex/label_flow_ink_checks.hpp", 40},
    {"tests/ui/flex_wpt_label_flow_ink.hpp", 90},
    {"tests/ui/flex_wpt_label_flow_text.hpp", 45},
    {"scripts/dev/flex_wpt_support/label_flow_ink_source.py", 85},
    {"scripts/dev/flex_wpt_support/label_flow_ink_control.py", 75},
    {"scripts/dev/flex_wpt_support/label_flow_ink.py", 60},
    {"tests/ci/flex_wpt_label_flow_ink_test.py", 110},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto host = read("tests/ui/flex_wpt_label_flow_ink.hpp");
  const auto text = read("tests/ui/flex_wpt_label_flow_text.hpp");
  const auto inputs = read(dir + "label_flow_ink_source.py");
  const auto paint = read(dir + "label_flow_ink.py");
  const auto control = read(dir + "label_flow_ink_control.py");
  require(has(host, "root.layout(input)") && has(host, "root.paint(list)") && has(host, "replace_text(") &&
              has(host, "visual_detail::stream(") && has(text, "grid_wpt::draw_label(") &&
              has(text, "runs.place(") && !has(host, "expected") && !has(inputs, "expected") &&
              !has(inputs, "label_flow_controls") && has(inputs, "panel glyph ") && has(inputs, "panel label_flow "),
          "native labelled flows must mutate the live tree and submit only authored inputs and word probes");
  require(has(paint, "compare_boxes(case, frames)") && has(paint, "label_flow_ink_control.stream(") &&
              has(paint, "match=actual == control") && has(control, "word(atlas,") &&
              !has(control, "protocol") && !has(control, "layout_bounds"),
          "position reference masks independently and retain the strict border-box assertions");
}

} // namespace framework_checks
