#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_forms_ink() {
  check_limits({
    {"tests/architecture/flex/forms_ink_checks.hpp", 45},
    {"tests/ui/flex_wpt_forms_ink.hpp", 95},
    {"tests/ui/flex_wpt_form_idle.hpp", 65},
    {"tests/ui/flex_wpt_form_roles.hpp", 45},
    {"tests/ui/flex_wpt_form_theme.hpp", 40},
    {"tests/ui/flex_wpt_form_legend.hpp", 55},
    {"scripts/dev/flex_wpt_support/flow_forms_paint.py", 75},
    {"scripts/dev/flex_wpt_support/forms_ink_source.py", 70},
    {"scripts/dev/flex_wpt_support/forms_ink_render.py", 85},
    {"scripts/dev/flex_wpt_support/forms_ink_fieldset.py", 75},
    {"scripts/dev/flex_wpt_support/forms_ink_parts.py", 65},
    {"scripts/dev/flex_wpt_support/forms_ink.py", 95},
    {"tests/ci/flex_wpt_forms_ink_test.py", 100},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto host = read("tests/ui/flex_wpt_forms_ink.hpp");
  const auto roles = read("tests/ui/flex_wpt_form_roles.hpp");
  const auto input = read(dir + "forms_ink_source.py");
  const auto ink = read(dir + "forms_ink.py");
  require(has(host, "tree->layout(input)") && has(host, "tree->paint(list)") &&
              has(host, "form_indicator(") && has(roles, "RangeInput*") &&
              has(roles, "ToggleControlElement*") && has(roles, "OptionHost*") &&
              has(input, "panel forms ") && !has(input, "expected") && !has(host, "expected"),
          "require real form hosts and keep placement out of form requests");
  require(has(ink, "compare_boxes(case, ") && has(ink, "parts.slider(") &&
              has(ink, "match=a == b") && has(ink, "render.toggle(") &&
              has(read(dir + "forms_ink_fieldset.py"), "row_ink_atlas.word(") &&
              has(read(dir + "forms_ink_render.py"), "visual_pixels.render("),
          "keep form geometry and compare both full surfaces, glyph masks and slider parts");
}

} // namespace framework_checks
