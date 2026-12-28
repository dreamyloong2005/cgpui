#pragma once

#include "../framework_fixes_checks.hpp"
#include "strip_nested_checks.hpp"
#include "self_ink_checks.hpp"
#include "label_flow_ink_checks.hpp"
#include "classic_ink_checks.hpp"
#include "baselines_ink_checks.hpp"
#include "line_runs_ink_checks.hpp"
#include "basis_ink_checks.hpp"
#include "generated_ink_checks.hpp"
#include "floats_ink_checks.hpp"
#include "forms_ink_checks.hpp"
#include "anonymous_ink_checks.hpp"

namespace framework_checks {

inline void check_flex_panel_ink() {
  check_flex_nested_strips();
  check_flex_self_ink();
  check_flex_label_flow_ink();
  check_flex_classic_ink();
  check_flex_baselines_ink();
  check_flex_line_runs_ink();
  check_flex_basis_ink();
  check_flex_generated_ink();
  check_flex_floats_ink();
  check_flex_forms_ink();
  check_flex_anonymous_ink();
  check_limits({
    {"tests/ui/flex_wpt_tile_ink.hpp", 45},
    {"scripts/dev/flex_wpt_support/tile_ink.py", 40},
    {"scripts/dev/flex_wpt_support/tile_ink_source.py", 40},
    {"scripts/dev/flex_wpt_support/tile_ink_control.py", 55},
    {"scripts/dev/flex_wpt_support/wrap_ink.py", 55},
    {"tests/ci/flex_wpt_wrap_ink_test.py", 85},
    {"tests/ci/flex_wpt_tile_ink_test.py", 95},
    {"tests/ui/flex_wpt_row_ink.hpp", 58},
    {"scripts/dev/flex_wpt_support/row_ink.py", 50},
    {"scripts/dev/flex_wpt_support/row_ink_source.py", 55},
    {"scripts/dev/flex_wpt_support/row_formats.py", 75},
    {"scripts/dev/flex_wpt_support/row_format_control.py", 35},
    {"tests/ui/flex_wpt_formatted_row.hpp", 50},
    {"tests/ci/flex_wpt_row_formats_test.py", 80},
    {"scripts/dev/flex_wpt_support/row_ink_control.py", 60},
    {"scripts/dev/flex_wpt_support/row_ink_atlas.py", 55},
    {"tests/ci/flex_wpt_row_ink_atlas_test.py", 90},
    {"tests/ci/flex_wpt_row_ink_test.py", 85},
    {"scripts/dev/flex_wpt_support/panel_ink.py", 80},
    {"scripts/dev/flex_wpt_support/panel_palette.py", 45},
    {"scripts/dev/flex_wpt_support/panel_strokes.py", 35},
    {"scripts/dev/flex_wpt_support/panel_flow.py", 45},
    {"scripts/dev/flex_wpt_support/panel_flow_evidence.py", 55},
    {"scripts/dev/flex_wpt_support/panel_series_evidence.py", 55},
    {"scripts/dev/flex_wpt_support/panel_content_evidence.py", 75},
    {"scripts/dev/flex_wpt_support/panel_host_evidence.py", 65},
    {"scripts/dev/flex_wpt_support/panel_scroll_evidence.py", 70},
    {"tests/ci/flex_wpt_panel_scroll_evidence_test.py", 85},
    {"tests/ci/flex_wpt_panel_content_evidence_test.py", 75},
    {"tests/ci/flex_wpt_panel_flow_test.py", 85},
    {"scripts/dev/flex_wpt_support/panel_controls.py", 55},
    {"scripts/dev/flex_wpt_support/panel_surface.py", 85},
    {"scripts/dev/flex_wpt_support/strip_ink.py", 70},
    {"tests/ci/flex_wpt_strip_ink_test.py", 105},
    {"tests/ui/flex_wpt_panel.hpp", 100},
    {"tests/ui/flex_wpt_panel_dispatch.hpp", 45},
    {"tests/ci/flex_wpt_panel_ink_test.py", 100},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto native = read("tests/ui/flex_wpt_panel.hpp");
  const auto compare = read(dir + "panel_ink.py");
  const auto queries = read(dir + "panel_palette.py");
  const auto strip = read(dir + "strip_ink.py");
  const auto panels = read(dir + "panel_controls.py");
  require(has(native, "dispatch_flow(mode, in)") && has(queries, "panel_flow.requests(") &&
              has(compare, "panel_flow.compare(") && !has(read("tests/ui/flex_wpt_panel_dispatch.hpp"), "expected") &&
              has(queries, "panel_strokes.fields(") && has(compare, "panel_strokes import rectangles") &&
              has(read(dir + "panel_strokes.py"), "in commands(stream)") &&
              !has(read(dir + "panel_flow.py"), "expected"),
          "route flow surfaces independently and expand observed strokes only after decoding");
  require(has(strip, "case[\"strip_controls\"]") && has(strip, "panel_controls.strip(layers)") &&
              has(strip, "_local(ink, target)") && has(strip, "reference_pixels.raster_region(") &&
              has(compare, "strip_ink.capture(") && !has(panels, "identities") &&
              has(read(dir + "reference_strips_control.py"), "layers.extend(") &&
              has(read(dir + "reference_strips_spacing.py"), "for fill, rect in tiles.items()") &&
              has(native, "mode == \"strips\"") && has(native, "outer.style.border_color = color(in)"),
          "capture overflowing strips before clipping, with independent reference colors and order");
  const auto rows = read(dir + "row_ink_source.py");
  const auto formats = read(dir + "row_formats.py");
  const auto labels = read("tests/ui/flex_wpt_formatted_row.hpp");
  require(has(rows, "row_formats.requests(") && has(formats, "panel formatted ") &&
              !has(formats, "expected") && !has(formats, "row_controls") &&
              has(labels, "grid_baseline(") && has(labels, "words(list,") &&
              has(read(dir + "row_format_control.py"), "word(atlas,") &&
              !has(read(dir + "row_format_control.py"), "protocol"),
          "compare decorated rows against unpositioned masks and independent control formatting");
  const auto letters = read("tests/ui/flex_wpt_row_ink.hpp");
  const auto atlas = read(dir + "row_ink_atlas.py");
  const auto tiles = read(dir + "tile_ink.py");
  const auto source = read(dir + "tile_ink_source.py");
  const auto target = read(dir + "tile_ink_control.py");
  const auto wrap = read(dir + "wrap_ink.py");
  require(has(tiles, "wrap_ink.render(viewport, stream") && has(wrap, "panel_surface.sides(") &&
              !has(wrap, "protocol") && has(read(dir + "reference_wrap.py"), "items=tiles.copy()") &&
              has(read(dir + "reference_align_content.py"), "_paint(target)") &&
              has(native, "!count && mode != \"tiles\""),
          "empty and overflowing wraps must paint independently of ordered reference boxes");
  require(has(tiles, "compare_boxes(case, frames)") && has(tiles, "visual_pixels.render(viewport, control)") &&
              has(source, "panel tiles ") && !has(source, "tile_controls") &&
              !has(source, "\"expected\"") && !has(source, "'expected'") &&
              has(target, "word(atlas,") && !has(target, "protocol") && !has(target, "layout_bounds") &&
              has(native, "TileLabel::read(") && has(read("tests/ui/flex_wpt_tile_ink.hpp"), "node.grid_baseline("),
          "compare the test-side tile paint against separately arranged control colors and digit masks");
  require(has(letters, "grid_wpt::paint_glyphs(") && has(letters, "g.device_baseline") &&
              has(atlas, "variants[phase][i]") && !has(atlas, "protocol") && !has(atlas, "layout_bounds") &&
              has(read(dir + "row_ink.py"), "compare_boxes(case, frames + measurements)") &&
              has(read(dir + "reference_order.py"), "row_controls=[other]"),
          "use independently positioned masks while retaining intrinsic probes and strict geometry");
  require(has(rows, "panel glyph ") && !has(rows, "expected") && !has(rows, "row_controls") &&
              !has(read(dir + "row_ink_control.py"), "protocol") &&
              has(letters, "node.grid_baseline(") && has(letters, "visual_detail::stream(") &&
              has(read(dir + "row_ink.py"), "visual_pixels.render(viewport, control)"),
          "place isolated word masks on the control without sending control dimensions to Flex");
  require(has(native, "root.layout(input)") && has(native, "root.paint(list)") &&
              has(read("tests/ui/flex_wpt_panel_words.hpp"), "run.wrap(text, width)") &&
              has(native, "words(list,") && has(native, "visual_detail::stream(") &&
              has(read("tests/ui/flex_wpt_test.cpp"), "panel_detail::query(") &&
              !has(native, "expected") && !has(queries, "expected") && !has(queries, "control"),
          "only authored trees and colors enter panel drawing");
  require(has(compare, "reference_pixels.compare_ink(") && has(compare, "compare_boxes(case, frames)") &&
              has(compare, "document_ink") && has(compare, "viewport_ink") &&
              has(compare, "list(viewport(expected))") && has(compare, "list(viewport(actual))") &&
              has(compare, "panel_controls.compose(case)") && !has(compare, "getBoundingClientRect") &&
              !has(read(dir + "panel_controls.py"), "protocol") && has(read(dir + "evaluate.py"), "panel_ink.compare("),
          "compare independent viewport ink in addition to whole-panel geometry");
}

} // namespace framework_checks
