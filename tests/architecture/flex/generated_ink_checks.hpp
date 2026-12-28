#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_generated_ink() {
  check_limits({
    {"tests/architecture/flex/generated_ink_checks.hpp", 45},
    {"tests/ui/flex_wpt_generated_ink.hpp", 60},
    {"scripts/dev/flex_wpt_support/generated_ink.py", 65},
    {"scripts/dev/flex_wpt_support/generated_ink_source.py", 75},
    {"scripts/dev/flex_wpt_support/generated_ink_stream.py", 70},
    {"scripts/dev/flex_wpt_support/generated_ink_control.py", 75},
    {"scripts/dev/flex_wpt_support/generated_text_panels.py", 70},
    {"tests/ci/flex_wpt_generated_ink_test.py", 95},
    {"tests/ci/flex_wpt_generated_text_test.py", 80},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto host = read("tests/ui/flex_wpt_generated_ink.hpp");
  const auto source = read(dir + "generated_ink_source.py");
  const auto control = read(dir + "generated_ink_control.py");
  const auto compare = read(dir + "generated_ink.py");
  const auto stream = read(dir + "generated_ink_stream.py");
  const auto phrases = read(dir + "generated_text_panels.py");
  require(has(host, "read_node(") && has(host, "LabelElement&") && has(host, "tree->layout(input)") &&
              has(host, "tree->paint(list)") && has(host, "visual_detail::stream(") && !has(host, "expected") &&
              has(source, "panel generated ") && has(source, "figure_ink_source.requests(") &&
              has(source, "_word(node,") && !has(source, "generated_controls") && !has(source, "expected"),
          "paint actual CSS-generated and anonymous items without transporting reference positions");
  require(has(phrases, "names.index(") && has(phrases, "color(css.get(") &&
              has(read(dir + "reference_run_source.py"), "resource(path, url, image)") &&
              has(read("tests/ui/flex_wpt_row_ink.hpp"), "mode != \"phrase\"") && !has(phrases, "protocol"),
          "keep inline order, actual PNG content and CSS colors independent of the test capture");
  require(has(compare, "compare_boxes(case, frames)") && has(compare, "match=actual == target") &&
              has(stream, "flow_figure_draws.observe(") && has(stream, "visual_pixels.render(") &&
              has(control, "row_ink_atlas.word(") && has(control, "text_spaces=True") &&
              !has(control, "protocol") && !has(control, "layout_bounds") && !has(control, "getBoundingClientRect"),
          "check real scaled image draws and independently placed preserved-space atlas masks plus all geometry");
}

} // namespace framework_checks
