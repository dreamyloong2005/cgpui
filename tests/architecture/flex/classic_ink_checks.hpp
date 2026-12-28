#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_classic_ink() {
  check_limits({
    {"tests/architecture/flex/classic_ink_checks.hpp", 40},
    {"tests/ui/flex_wpt_classic_ink.hpp", 95},
    {"scripts/dev/flex_wpt_support/classic_ink_source.py", 60},
    {"scripts/dev/flex_wpt_support/classic_ink_control.py", 85},
    {"scripts/dev/flex_wpt_support/classic_ink.py", 60},
    {"tests/ci/flex_wpt_classic_ink_test.py", 90},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto host = read("tests/ui/flex_wpt_classic_ink.hpp");
  const auto inputs = read(dir + "classic_ink_source.py");
  const auto ink = read(dir + "classic_ink.py");
  const auto control = read(dir + "classic_ink_control.py");
  require(has(host, "read_node(") && has(host, "tree->layout(input)") && has(host, "tree->paint(background)") &&
              has(host, "self_label(") && has(host, "grid_wpt::paint_glyphs(") && has(host, "cmd.clip_rect") &&
              !has(host, "expected") && !has(inputs, "expected") && !has(inputs, "classic_controls") &&
              has(inputs, "panel classic ") && has(inputs, "_word(node,"),
          "paint original classic items including nested text without passing reference positions");
  require(has(ink, "compare_boxes(case, frames)") && has(ink, "match=actual == target") &&
              has(ink, "classic_ink_control.paint(") && has(control, "self_ink_text.labels(") &&
              has(control, "table_ink_glyphs.label(") && !has(control, "protocol") &&
              !has(control, "layout_bounds") && !has(control, "getBoundingClientRect"),
          "independently place and clip control glyphs while preserving every intrinsic geometry check");
}

} // namespace framework_checks
