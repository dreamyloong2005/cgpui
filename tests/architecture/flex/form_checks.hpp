#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_form_controls() {
  check_limits({
    {"tests/ui/flex_wpt_form_labels.hpp", 80},
    {"scripts/dev/flex_wpt_support/flow_forms.py", 110},
    {"scripts/dev/flex_wpt_support/flow_forms_source.py", 80},
    {"scripts/dev/flex_wpt_support/flow_forms_boxes.py", 95},
    {"scripts/dev/flex_wpt_support/flow_forms_fieldset.py", 85},
    {"tests/ci/flex_wpt_flow_forms_test.py", 105},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto labels = read("tests/ui/flex_wpt_form_labels.hpp");
  const auto forms = read("tests/ui/flex_wpt_forms.hpp");
  const auto inputs = read(dir + "flow_forms_boxes.py");
  require(has(read(dir + "flows.py"), "flow_forms.collect(") &&
              has(read(dir + "flow_forms_fieldset.py"), "measure_baseline=True") &&
              !has(inputs, "\"expected\"") && !has(inputs, "getBoundingClientRect") &&
              has(labels, "measure_text(") && !has(labels, "\"expected\"") && !has(labels, "_internal.hpp") &&
              has(forms, "return thumb_rect()") && has(forms, "return track_rect()"),
          "observe real range parts and native text metrics separately from the form control reference");
}

} // namespace framework_checks
