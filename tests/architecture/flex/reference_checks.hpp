#pragma once

#include "../framework_fixes_checks.hpp"
#include "writing_ink_checks.hpp"

namespace framework_checks {

inline void check_flex_reference() {
  check_flex_writing_ink();
  check_limits({
    {"scripts/dev/flex_wpt_support/corpus.py", 120},
    {"scripts/dev/flex_wpt_support/manifest_generator.py", 75},
    {"scripts/dev/flex_wpt_support/pinned_manifest.py", 60},
    {"scripts/dev/flex_wpt_support/inventory.py", 55},
    {"scripts/dev/flex_wpt_support/position.py", 80},
    {"scripts/dev/flex_wpt_support/position_controls.py", 100},
    {"scripts/dev/flex_wpt_support/position_floats.py", 90},
    {"scripts/dev/flex_wpt_support/position_pairs.py", 60},
    {"scripts/dev/flex_wpt_support/position_panels.py", 110},
    {"scripts/dev/flex_wpt_support/position_pixels.py", 80},
    {"scripts/dev/flex_wpt_support/position_source.py", 125},
    {"scripts/dev/flex_wpt_support/position_style.py", 105},
    {"scripts/dev/flex_wpt_support/reference.py", 55},
    {"scripts/dev/flex_wpt_support/reference_align_content.py", 90},
    {"scripts/dev/flex_wpt_support/reference_alignment_source.py", 120},
    {"scripts/dev/flex_wpt_support/reference_baseline.py", 115},
    {"scripts/dev/flex_wpt_support/reference_baseline_atomic.py", 85},
    {"scripts/dev/flex_wpt_support/reference_baseline_source.py", 110},
    {"scripts/dev/flex_wpt_support/reference_baseline_flow.py", 115},
    {"scripts/dev/flex_wpt_support/reference_self.py", 115},
    {"scripts/dev/flex_wpt_support/reference_self_columns.py", 105},
    {"scripts/dev/flex_wpt_support/reference_self_groups.py", 115},
    {"scripts/dev/flex_wpt_support/reference_self_lines.py", 90},
    {"scripts/dev/flex_wpt_support/reference_self_offsets.py", 42},
    {"tests/ui/flex_wpt_inline_shift.hpp", 40},
    {"scripts/dev/flex_wpt_support/reference_self_rows.py", 90},
    {"scripts/dev/flex_wpt_support/reference_self_sideways.py", 85},
    {"scripts/dev/flex_wpt_support/reference_self_stretch.py", 65},
    {"scripts/dev/flex_wpt_support/reference_solid.py", 115},
    {"scripts/dev/flex_wpt_support/reference_blocks.py", 100},
    {"scripts/dev/flex_wpt_support/reference_collapse.py", 115},
    {"scripts/dev/flex_wpt_support/strut_surface.py", 50},
    {"scripts/dev/flex_wpt_support/reference_classic.py", 95},
    {"scripts/dev/flex_wpt_support/reference_classic_blank.py", 115},
    {"scripts/dev/flex_wpt_support/reference_classic_source.py", 130},
    {"scripts/dev/flex_wpt_support/reference_classic_rows.py", 115},
    {"scripts/dev/flex_wpt_support/reference_classic_nested.py", 110},
    {"scripts/dev/flex_wpt_support/reference_classic_text.py", 115},
    {"scripts/dev/flex_wpt_support/reference_content.py", 110},
    {"scripts/dev/flex_wpt_support/reference_content_flow.py", 120},
    {"scripts/dev/flex_wpt_support/reference_css.py", 130},
    {"scripts/dev/flex_wpt_support/reference_gutters.py", 90},
    {"scripts/dev/flex_wpt_support/reference_gutter_lines.py", 110},
    {"scripts/dev/flex_wpt_support/reference_images.py", 100},
    {"scripts/dev/flex_wpt_support/reference_labels.py", 35},
    {"scripts/dev/flex_wpt_support/reference_manual.py", 45},
    {"scripts/dev/flex_wpt_support/reference_min.py", 115},
    {"scripts/dev/flex_wpt_support/reference_min_resources.py", 125},
    {"scripts/dev/flex_wpt_support/reference_nested.py", 100},
    {"scripts/dev/flex_wpt_support/reference_order.py", 80},
    {"scripts/dev/flex_wpt_support/reference_paint_panels.py", 105},
    {"scripts/dev/flex_wpt_support/reference_paint_planes.py", 100},
    {"scripts/dev/flex_wpt_support/reference_overflow.py", 95},
    {"scripts/dev/flex_wpt_support/reference_overflow_flow.py", 100},
    {"scripts/dev/flex_wpt_support/reference_pixels.py", 140},
    {"scripts/dev/flex_wpt_support/reference_replaced.py", 95},
    {"scripts/dev/flex_wpt_support/reference_replaced_flow.py", 100},
    {"scripts/dev/flex_wpt_support/reference_row_controls.py", 120},
    {"scripts/dev/flex_wpt_support/reference_rows.py", 125},
    {"scripts/dev/flex_wpt_support/reference_rows_source.py", 115},
    {"scripts/dev/flex_wpt_support/reference_runs.py", 95},
    {"scripts/dev/flex_wpt_support/reference_run_source.py", 90},
    {"scripts/dev/flex_wpt_support/reference_run_controls.py", 85},
    {"scripts/dev/flex_wpt_support/reference_sizing.py", 115},
    {"scripts/dev/flex_wpt_support/reference_text_panels.py", 105},
    {"scripts/dev/flex_wpt_support/reference_text_controls.py", 75},
    {"scripts/dev/flex_wpt_support/reference_text_order.py", 105},
    {"scripts/dev/flex_wpt_support/reference_text_wrap.py", 105},
    {"scripts/dev/flex_wpt_support/reference_text_wrap_controls.py", 35},
    {"tests/ci/flex_wpt_text_panels_test.py", 75},
    {"scripts/dev/flex_wpt_support/reference_source.py", 115},
    {"scripts/dev/flex_wpt_support/reference_strips.py", 100},
    {"scripts/dev/flex_wpt_support/reference_strips_control.py", 95},
    {"scripts/dev/flex_wpt_support/reference_strips_viewport.py", 75},
    {"scripts/dev/flex_wpt_support/reference_strips_edges.py", 95},
    {"scripts/dev/flex_wpt_support/reference_strips_source.py", 100},
    {"scripts/dev/flex_wpt_support/reference_strips_spacers.py", 80},
    {"scripts/dev/flex_wpt_support/reference_strips_spacing.py", 100},
    {"scripts/dev/flex_wpt_support/reference_tile_flow.py", 125},
    {"scripts/dev/flex_wpt_support/reference_tiles.py", 95},
    {"scripts/dev/flex_wpt_support/reference_visual.py", 70},
    {"scripts/dev/flex_wpt_support/reference_visual_source.py", 100},
    {"scripts/dev/flex_wpt_support/reference_wrap.py", 110},
    {"scripts/dev/flex_wpt_support/reference_wrap_flow.py", 85},
    {"scripts/dev/flex_wpt_support/reference_writing.py", 100},
    {"scripts/dev/flex_wpt_support/reference_writing_blocks.py", 110},
    {"scripts/dev/flex_wpt_support/reference_writing_flow.py", 95},
    {"tests/ci/flex_wpt_corpus_test.py", 115},
    {"tests/ci/flex_wpt_position_test.py", 125},
    {"tests/ci/flex_wpt_reference_test.py", 135},
    {"tests/ci/flex_wpt_reference_alignment_test.py", 120},
    {"tests/ci/flex_wpt_reference_collapse_test.py", 75},
    {"tests/ci/flex_wpt_reference_classic_test.py", 120},
    {"tests/ci/flex_wpt_reference_content_test.py", 120},
    {"tests/ci/flex_wpt_reference_nested_test.py", 110},
    {"tests/ci/flex_wpt_reference_panels_test.py", 125},
    {"tests/ci/flex_wpt_reference_replaced_test.py", 85},
    {"tests/ci/flex_wpt_reference_rows_test.py", 160},
    {"tests/ci/flex_wpt_reference_sizing_test.py", 105},
    {"tests/ci/flex_wpt_reference_strips_test.py", 150},
    {"tests/ci/flex_wpt_reference_visual_test.py", 130},
    {"tests/ci/flex_wpt_reference_wrap_test.py", 90},
    {"tests/ci/flex_wpt_reference_writing_test.py", 90},
  });
  const std::string root = "scripts/dev/flex_wpt_support/";
  const auto inventory = read(root + "inventory.py");
  require(has(read(root + "corpus.py"), "checked_bytes(root, entries, SOURCES)") &&
              has(read(root + "manifest_generator.py"), "from manifest.manifest import") &&
              has(read(root + "pinned_manifest.py"), "manifest_generator.generate(root)") &&
              has(inventory, "pinned_manifest.load(") && has(inventory, "pinned_manifest.verify("),
          "classify the entire verified Flexbox tree with the pinned upstream WPT manifest");
  const auto dispatch = read(root + "reference.py");
  const auto solid = read(root + "reference_solid.py");
  const auto visual = read(root + "reference_visual.py");
  require(has(inventory, "reference_manual.review(") && has(read(root + "evaluate.py"), "reference_visual.observe(") &&
              has(visual, "observations=") && !has(visual, "passed"),
          "record native visual evidence without granting a WPT pass before human review");
  require(has(dispatch, "reference_solid.collect(") && !has(dispatch, "def _container(") &&
              has(solid, "target = Diagram(") && has(solid, "reference_blocks(target)") &&
              has(read(root + "reference_pixels.py"), "raster(actual, height)") &&
              has(read(root + "reference_pixels.py"), "raster(case[\"expected\"], height)") &&
              has(read(root + "reference_rows.py"), "measure_text=True"),
          "keep reference parsing, native requests and control comparison separate");
  for (const auto* name : {"reference_blocks", "reference_row_controls", "reference_tile_flow",
                           "reference_self_columns", "reference_self_groups", "reference_self_rows",
                           "reference_baseline_atomic", "reference_baseline_flow", "reference_overflow_flow",
                           "reference_content_flow", "reference_classic_rows", "reference_classic_nested",
                           "reference_classic_text", "reference_gutter_lines", "reference_paint_planes", "reference_run_controls",
                           "reference_self_sideways", "reference_self_stretch", "reference_self_offsets",
                           "reference_strips_viewport", "reference_strips_control", "reference_strips_spacing", "strut_surface",
                           "reference_wrap_flow", "reference_text_controls",
                           "reference_replaced_flow", "reference_writing_flow", "position_controls", "position_floats"}) {
    const auto control = read(root + name + ".py");
    require(!has(control, "protocol") && !has(control, "getBoundingClientRect") &&
                !has(control, "computed_styles") && !has(control, "element_flex_"),
            root + name + " must derive reference rectangles independently of the Flex solver and browser layout");
  }
}

} // namespace framework_checks
