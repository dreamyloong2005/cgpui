#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_baselines_ink() {
  check_limits({
    {"tests/architecture/flex/baselines_ink_checks.hpp", 40},
    {"tests/ui/flex_wpt_baselines_ink.hpp", 65},
    {"scripts/dev/flex_wpt_support/reference_baseline_ink.py", 60},
    {"scripts/dev/flex_wpt_support/baselines_ink.py", 85},
    {"scripts/dev/flex_wpt_support/baselines_ink_source.py", 40},
    {"scripts/dev/flex_wpt_support/baselines_ink_control.py", 60},
    {"tests/ci/flex_wpt_baselines_ink_test.py", 90},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto host = read("tests/ui/flex_wpt_baselines_ink.hpp");
  const auto source = read(dir + "baselines_ink_source.py");
  const auto target = read(dir + "baselines_ink_control.py");
  const auto paint = read(dir + "baselines_ink.py");
  require(has(host, "tree->layout(input)") && has(host, "tree->paint(list)") &&
              has(host, "visibility_hidden") && has(host, "visual_detail::stream(") &&
              has(source, "panel baselines ") && has(source, "panel glyph ") &&
              !has(source, "baselines_controls") && !has(source, "expected") && !has(host, "expected"),
          "observe real inline hosts and keep authored baseline inputs independent of reference plans");
  require(has(read(dir + "reference_baseline.py"), "ink.control(b, plan,") &&
              has(paint, "compare_boxes(case, frames)") && has(paint, "match=actual == control") &&
              has(paint, "baselines_ink_control.stream(") && has(target, "word(atlas,") &&
              !has(target, "protocol") && !has(target, "layout_bounds"),
          "composite independently placed baseline labels in addition to strict geometry");
}

} // namespace framework_checks
