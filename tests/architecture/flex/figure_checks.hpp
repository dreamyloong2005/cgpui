#pragma once

#include "../framework_fixes_checks.hpp"
#include "replaced_checks.hpp"

namespace framework_checks {

inline void check_flex_figure_controls() {
  check_flex_replaced_ink();
  check_limits({
    {"scripts/dev/flex_wpt_support/flow_figure.py", 60},
    {"scripts/dev/flex_wpt_support/flow_figure_source.py", 95},
    {"scripts/dev/flex_wpt_support/flow_figure_images.py", 80},
    {"scripts/dev/flex_wpt_support/flow_figure_vertical.py", 115},
    {"tests/ci/flex_wpt_flow_figure_test.py", 95},
    {"scripts/dev/flex_wpt_support/figure_ink.py", 45},
    {"scripts/dev/flex_wpt_support/figure_ink_source.py", 50},
    {"scripts/dev/flex_wpt_support/flow_figure_assets.py", 45},
    {"scripts/dev/flex_wpt_support/flow_figure_control.py", 50},
    {"scripts/dev/flex_wpt_support/flow_figure_digits.py", 80},
    {"scripts/dev/flex_wpt_support/flow_figure_draws.py", 70},
    {"scripts/dev/flex_wpt_support/flow_figure_surfaces.py", 40},
    {"tests/ui/flex_wpt_figure_ink.hpp", 75},
    {"tests/ui/flex_wpt_figure_labels.hpp", 95},
    {"tests/ci/flex_wpt_figure_ink_test.py", 100},
    {"tests/ci/flex_wpt_sizing_ink_test.py", 75},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto input = read(dir + "flow_figure_source.py");
  const auto compare = read(dir + "flow_figure.py");
  const auto sizing = read(dir + "reference_sizing.py");
  require(has(sizing, "for color, frame in frames.items()") && has(sizing, "strip_controls=controls") &&
              has(sizing, "flow(test, target, vertical)") && !has(sizing, "protocol"),
          "render only the independent float or stack control items but keep every zero-sized test box");
  require(has(read(dir + "flows.py"), "flow_figure.collect(") &&
              has(input, "local_pair(") && has(input, "svg_root(") && has(input, "png_dimensions(") &&
              !has(input, "getBoundingClientRect") && has(compare, "compare_ink(") &&
              has(compare, "observed_labels") && has(compare, "reference_labels"),
          "derive intrinsic image data from resources; compare vertical line ink and labels independently");
  const auto source = read(dir + "figure_ink_source.py");
  const auto native = read("tests/ui/flex_wpt_figure_ink.hpp");
  const auto ink = read(dir + "figure_ink.py");
  require(has(source, "panel figure ") && !has(source, "expected") && !has(source, "control") &&
              has(native, "tree->paint(list)") && has(native, "draw.bounds") && has(native, "cmd.clip_rect") &&
              has(native, "draw.asset.id") && has(read(dir + "flow_figure_assets.py"), "png.describe(") &&
              has(ink, "compare_boxes(case, [frames])") && has(ink, "flow_figure_control.rectangles(case)") &&
              !has(read(dir + "flow_figure_control.py"), "protocol"),
          "figure image and box controls must not supply the native layout, paint or texture identity");
  const auto text = read("tests/ui/flex_wpt_figure_labels.hpp");
  require(has(text, "item.layout_bounds()") && has(text, "GridWritingMode::vertical_rl") &&
              has(text, "grid_wpt::paint_glyphs(") && has(ink, "glyphs == labels") &&
              has(read(dir + "flow_figure_digits.py"), "reference_labels"),
          "require actual upright glyphs against independently placed digit probes");
}

} // namespace framework_checks
