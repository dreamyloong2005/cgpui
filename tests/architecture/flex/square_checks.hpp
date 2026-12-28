#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_square() {
  check_limits({
    {"tests/architecture/flex/square_checks.hpp", 80},
    {"tests/ci/flex_wpt_square_test.py", 125},
    {"tests/ci/flex_wpt_square_flow_test.py", 95},
    {"tests/ci/flex_wpt_square_replaced_test.py", 90},
    {"tests/ci/flex_wpt_square_events_test.py", 80},
    {"tests/ci/flex_wpt_square_clone_test.py", 65},
    {"scripts/dev/flex_wpt_support/square_source.py", 115},
    {"scripts/dev/flex_wpt_support/square_local.py", 95},
    {"scripts/dev/flex_wpt_support/square_image_load.py", 60},
    {"tests/ci/flex_wpt_square_local_test.py", 90},
    {"scripts/dev/flex_wpt_support/square_mutations.py", 90},
    {"scripts/dev/flex_wpt_support/square.py", 125},
    {"scripts/dev/flex_wpt_support/square_paint.py", 100},
    {"scripts/dev/flex_wpt_support/square_bitmap.py", 80},
    {"scripts/dev/flex_wpt_support/square_transparency.py", 60},
    {"tests/ci/flex_wpt_square_transparency_test.py", 90},
    {"scripts/dev/flex_wpt_support/square_observed.py", 80},
    {"scripts/dev/flex_wpt_support/square_border.py", 65},
    {"scripts/dev/flex_wpt_support/square_brushes.py", 55},
    {"scripts/dev/flex_wpt_support/square_commands.py", 80},
    {"tests/ci/flex_wpt_square_image_paint_test.py", 85},
    {"tests/ci/flex_wpt_square_observed_test.py", 90},
    {"tests/ui/flex_wpt_paint_image.hpp", 60},
    {"tests/ui/flex_wpt_paint_box.hpp", 65},
    {"tests/ui/flex_wpt_paint.hpp", 85},
    {"tests/ci/flex_wpt_square_paint_test.py", 85},
    {"scripts/dev/flex_wpt_support/square_images.py", 100},
    {"scripts/dev/flex_wpt_support/square_boxes.py", 135},
    {"scripts/dev/flex_wpt_support/square_flow.py", 115},
    {"scripts/dev/flex_wpt_support/square_replaced.py", 90},
    {"scripts/dev/flex_wpt_support/square_events.py", 90},
    {"scripts/dev/flex_wpt_support/square_clone.py", 50},
    {"scripts/dev/flex_wpt_support/square_glyphs.py", 100},
    {"tests/ci/flex_wpt_square_glyphs_test.py", 80},
    {"tests/ui/flex_wpt_glyph_paint.hpp", 55},
    {"scripts/dev/flex_wpt_support/square_raster.py", 95},
  });
  const auto local = read("scripts/dev/flex_wpt_support/square_local.py");
  require(has(local, "reference_blocks(target)") && !has(local, "protocol") &&
              has(read("scripts/dev/flex_wpt_support/square_source.py"), "square_image_load.stages(") &&
              has(read("scripts/dev/flex_wpt_support/square_image_load.py"), "png._unfilter("),
          "separate fixed color controls from native requests and validate the entire image before load");
  const auto paint = read("tests/ui/flex_wpt_paint.hpp");
  require(has(paint, "tree->paint(list)") && has(paint, "cmd.clip_rect") && !has(paint, "expected"),
          "paint-order assertions must observe native drawing commands and clips");
  const auto bitmap = read("tests/ui/flex_wpt_paint_image.hpp");
  const auto observed = read("scripts/dev/flex_wpt_support/square_observed.py");
  require(has(paint, "write_bitmap(out, cmd, nodes)") && has(bitmap, "PaintCommandKind::image") &&
              has(bitmap, "draw.asset.id") && has(bitmap, "draw.bounds") && !has(bitmap, "expected") &&
              has(observed, "layout_ink=layout"),
          "observe ImagePaint separately from its background and retain layout comparisons");
  require(has(bitmap, "cmd.metadata == PaintMetadata{.opacity=0}") &&
              has(read("scripts/dev/flex_wpt_support/square_commands.py"), "opacity != asset[\"opacity\"]") &&
              has(read("scripts/dev/flex_wpt_support/square_transparency.py"), "asset[\"bounds\"] != frame"),
          "a transparent image still requires a live draw, composed opacity and correct bounds");
  const auto stroke = read("tests/ui/flex_wpt_paint_box.hpp");
  require(has(paint, "update_node(in, *tree") && has(paint, "dump_bounds(nodes)") &&
              has(paint, "write_stroke(out, cmd)") && has(stroke, "cmd.rounded_rect") &&
              has(stroke, "box.border_width") && !has(stroke, "expected") && has(observed, "relayout_steps"),
          "replay mutations on live native elements and preserve rectangular stroke commands");
}

} // namespace framework_checks
