#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_symbol_ink() {
  check_limits({
    {"tests/architecture/flex/symbol_ink_checks.hpp", 45},
    {"tests/ui/flex_wpt_symbol_ink.hpp", 85},
    {"tests/ui/flex_wpt_symbol_pixels.hpp", 65},
    {"scripts/dev/flex_wpt_support/symbol_ink_source.py", 90},
    {"scripts/dev/flex_wpt_support/symbol_ink_control.py", 80},
    {"scripts/dev/flex_wpt_support/symbol_ink_stream.py", 65},
    {"scripts/dev/flex_wpt_support/symbol_ink.py", 85},
    {"tests/ci/flex_wpt_symbol_ink_test.py", 105},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto source = read(dir + "symbol_ink_source.py");
  const auto native = read("tests/ui/flex_wpt_symbol_ink.hpp");
  const auto pixels = read("tests/ui/flex_wpt_symbol_pixels.hpp");
  require(has(read(dir + "flows_svg.py"), "symbol_ink_source.describe(target)") &&
              has(read(dir + "replaced_ink_source.py"), "symbol_ink_source.requests(") &&
              has(source, "panel replaced svg") && has(source, "<use xlink:href=") &&
              !has(source, "expected") && !has(source, "replaced_controls") &&
              has(native, "update_node(") && has(native, "svg_image_source(") &&
              has(native, "tree->paint(list)") && has(native, "figure_commands(") &&
              has(pixels, "rasterize_svg(") && has(pixels, "draw.image.bounds.size"),
          "paint retained SVG uses at the native image viewport without passing reference widths");
  const auto check = read(dir + "symbol_ink.py");
  const auto control = read(dir + "symbol_ink_control.py");
  require(has(check, "compare_boxes(case, frames)") && has(check, "symbol_ink_control.pixels(") &&
              has(check, "row_ink_atlas.word(") && has(check, "rgba == fixed") &&
              has(check, "actual_png == control_png") && has(control, "_contours(resource)") &&
              !has(control, "protocol") && !has(control, "getBoundingClientRect") &&
              has(read(dir + "symbol_ink_stream.py"), "flow_figure_draws.observe("),
          "check the exact independent control area, unclipped atlas and premultiplied texture");
}

} // namespace framework_checks
