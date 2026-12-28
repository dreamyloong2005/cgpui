#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_grid_wpt_hosts() {
  check_limits({
    {"scripts/dev/grid_wpt_support/crash_observers.py", 85},
    {"tests/ui/grid_wpt_abspos.hpp", 95},
    {"tests/ui/grid_wpt_ahem.hpp", 122},
    {"tests/ui/grid_wpt_ahem_ink.hpp", 42},
    {"tests/ui/grid_wpt_algorithm.hpp", 95},
    {"tests/ui/grid_wpt_algorithm_prose.hpp", 150},
    {"tests/ui/grid_wpt_alignment.hpp", 115},
    {"tests/ui/grid_wpt_alignment_container.hpp", 115},
    {"tests/ui/grid_wpt_alignment_controls.hpp", 105},
    {"tests/ui/grid_wpt_alignment_flex.hpp", 75},
    {"tests/ui/grid_wpt_alignment_inline.hpp", 70},
    {"tests/ui/grid_wpt_alignment_scroll.hpp", 90},
    {"tests/ui/grid_wpt_alignment_synthesis.hpp", 50},
    {"tests/ui/grid_wpt_anonymous.hpp", 65},
    {"tests/ui/grid_wpt_assignments.hpp", 75},
    {"tests/ui/grid_wpt_atomic_baselines.hpp", 110},
    {"tests/ui/grid_wpt_baseline.hpp", 50},
    {"tests/ui/grid_wpt_baseline_panels.hpp", 135},
    {"tests/ui/grid_wpt_baseline_span.hpp", 105},
    {"tests/ui/grid_wpt_bitmap.hpp", 70},
    {"tests/ui/grid_wpt_block_edit.hpp", 35},
    {"tests/ui/grid_wpt_block_hosts.hpp", 85},
    {"tests/ui/grid_wpt_bounds.hpp", 60},
    {"tests/ui/grid_wpt_boxes.hpp", 115},
    {"tests/ui/grid_wpt_captioned_block.hpp", 45},
    {"tests/ui/grid_wpt_clip.hpp", 50},
    {"tests/ui/grid_wpt_contained_paint.hpp", 85},
    {"tests/ui/grid_wpt_contained_panels.hpp", 105},
    {"tests/ui/grid_wpt_content_fill.hpp", 65},
    {"tests/ui/grid_wpt_content_flow.hpp", 90},
    {"tests/ui/grid_wpt_controls.hpp", 40},
    {"tests/ui/grid_wpt_counter_frames.hpp", 60},
    {"tests/ui/grid_wpt_crash_content.hpp", 100},
    {"tests/ui/grid_wpt_crash_mutations.hpp", 90},
    {"tests/ui/grid_wpt_cssom.hpp", 55},
    {"tests/ui/grid_wpt_definition_programs.hpp", 75},
    {"tests/ui/grid_wpt_detached.hpp", 45},
    {"tests/ui/grid_wpt_document_scroll.hpp", 75},
    {"tests/ui/grid_wpt_editing.hpp", 45},
    {"tests/ui/grid_wpt_external_hosts.hpp", 90},
    {"tests/ui/grid_wpt_fieldset.hpp", 90},
    {"tests/ui/grid_wpt_first_line.hpp", 95},
    {"tests/ui/grid_wpt_first_text.hpp", 85},
    {"tests/ui/grid_wpt_flex.hpp", 125},
    {"tests/ui/grid_wpt_flex_containers.hpp", 130},
    {"tests/ui/grid_wpt_flex_diagram.hpp", 100},
    {"tests/ui/grid_wpt_float_pair.hpp", 90},
    {"tests/ui/grid_wpt_font_metrics.hpp", 34},
    {"tests/ui/grid_wpt_formatting_context.hpp", 85},
    {"tests/ui/grid_wpt_frame.hpp", 40},
    {"tests/ui/grid_wpt_glyph_label.hpp", 95},
    {"tests/ui/grid_wpt_glyphs.hpp", 85},
    {"tests/ui/grid_wpt_gutter_panel.hpp", 125},
    {"tests/ui/grid_wpt_hit.hpp", 65},
    {"tests/ui/grid_wpt_host_dispatch.hpp", 50},
    {"tests/ui/grid_wpt_image_alpha.hpp", 60},
    {"tests/ui/grid_wpt_image_change.hpp", 40},
    {"tests/ui/grid_wpt_image_clip.hpp", 30},
    {"tests/ui/grid_wpt_image_hosts.hpp", 25},
    {"tests/ui/grid_wpt_image_margin.hpp", 105},
    {"tests/ui/grid_wpt_images.hpp", 85},
    {"tests/ui/grid_wpt_inline_line.hpp", 55},
    {"tests/ui/grid_wpt_inline_strips.hpp", 85},
    {"tests/ui/grid_wpt_item_buttons.hpp", 110},
    {"tests/ui/grid_wpt_item_flex.hpp", 55},
    {"tests/ui/grid_wpt_item_frames.hpp", 70},
    {"tests/ui/grid_wpt_item_hosts.hpp", 30},
    {"tests/ui/grid_wpt_item_resizes.hpp", 85},
    {"tests/ui/grid_wpt_item_scroll.hpp", 70},
    {"tests/ui/grid_wpt_item_states.hpp", 95},
    {"tests/ui/grid_wpt_item_table.hpp", 70},
    {"tests/ui/grid_wpt_item_text.hpp", 120},
    {"tests/ui/grid_wpt_item_tracks.hpp", 50},
    {"tests/ui/grid_wpt_items.hpp", 55},
    {"tests/ui/grid_wpt_labels.hpp", 60},
    {"tests/ui/grid_wpt_model_blocks.hpp", 125},
    {"tests/ui/grid_wpt_model_button.hpp", 70},
    {"tests/ui/grid_wpt_model_display.hpp", 95},
    {"tests/ui/grid_wpt_model_empty.hpp", 55},
    {"tests/ui/grid_wpt_model_stale.hpp", 120},
    {"tests/ui/grid_wpt_mutations.hpp", 155},
    {"tests/ui/grid_wpt_nested_blocks.hpp", 80},
    {"tests/ui/grid_wpt_outlines.hpp", 55},
    {"tests/ui/grid_wpt_overflow_flex.hpp", 55},
    {"tests/ui/grid_wpt_pages.hpp", 100},
    {"tests/ui/grid_wpt_paint.hpp", 100},
    {"tests/ui/grid_wpt_paragraph.hpp", 130},
    {"tests/ui/grid_wpt_paused_tracks.hpp", 25},
    {"tests/ui/grid_wpt_position_updates.hpp", 110},
    {"tests/ui/grid_wpt_protocol.hpp", 110},
    {"tests/ui/grid_wpt_relative_item.hpp", 90},
    {"tests/ui/grid_wpt_relayout.hpp", 65},
    {"tests/ui/grid_wpt_relayout_edges.hpp", 40},
    {"tests/ui/grid_wpt_relayout_height.hpp", 60},
    {"tests/ui/grid_wpt_relayout_inline.hpp", 110},
    {"tests/ui/grid_wpt_relayout_query.hpp", 105},
    {"tests/ui/grid_wpt_relayout_scroll.hpp", 50},
    {"tests/ui/grid_wpt_relayout_size.hpp", 45},
    {"tests/ui/grid_wpt_relayout_text.hpp", 140},
    {"tests/ui/grid_wpt_replaced_items.hpp", 95},
    {"tests/ui/grid_wpt_retained_blocks.hpp", 115},
    {"tests/ui/grid_wpt_rtl_runs.hpp", 30},
    {"tests/ui/grid_wpt_scroll_basis.hpp", 78},
    {"tests/ui/grid_wpt_scroll_dispatch.hpp", 26},
    {"tests/ui/grid_wpt_scroll_frame.hpp", 80},
    {"tests/ui/grid_wpt_scrollport.hpp", 100},
    {"tests/ui/grid_wpt_scrollport_paint.hpp", 80},
    {"tests/ui/grid_wpt_shrinkwrap.hpp", 120},
    {"tests/ui/grid_wpt_sideways.hpp", 45},
    {"tests/ui/grid_wpt_stale_document.hpp", 110},
    {"tests/ui/grid_wpt_sticky_scroll.hpp", 60},
    {"tests/ui/grid_wpt_style.hpp", 65},
    {"tests/ui/grid_wpt_subgrid_baselines.hpp", 75},
    {"tests/ui/grid_wpt_subgrid_ratios.hpp", 38},
    {"tests/ui/grid_wpt_svg_observers.hpp", 90},
    {"tests/ui/grid_wpt_svg_resources.hpp", 125},
    {"tests/ui/grid_wpt_table.hpp", 95},
    {"tests/ui/grid_wpt_table_crash.hpp", 145},
    {"tests/ui/grid_wpt_table_item.hpp", 130},
    {"tests/ui/grid_wpt_table_paint.hpp", 115},
    {"tests/ui/grid_wpt_table_rows.hpp", 110},
    {"tests/ui/grid_wpt_test.cpp", 105},
    {"tests/ui/grid_wpt_transport.hpp", 55},
    {"tests/ui/grid_wpt_track_frame.hpp", 60},
    {"tests/ui/grid_wpt_values.hpp", 125},
    {"tests/ui/grid_wpt_vector_image.hpp", 100},
    {"tests/ui/grid_wpt_word_clip.hpp", 30},
    {"tests/ui/grid_wpt_word_position.hpp", 30},
    {"tests/ui/grid_wpt_words.hpp", 70},
    {"tests/ui/grid_wpt_zoom.hpp", 65},
  });
  require(has(read("tests/ui/grid_wpt_assignments.hpp"), "style_read(") &&
              has(read("tests/ui/grid_wpt_cssom.hpp"), "style_read(r, css,") &&
              has(read("tests/ui/grid_wpt_values.hpp"), "style_read(r, css,"),
          "computed track queries must retain the fixture display for both native and CSSOM replay");
  require(has(read("tests/ui/grid_wpt_transport.hpp"), "fs::copy_file(") &&
              has(read("tests/ui/grid_wpt_test.cpp"), "grid_wpt::run_file(") &&
              !has(read("tests/ui/grid_wpt_test.cpp"), "read_request("),
          "The transport owns native adapter capture and request parsing");
  require(has(read("tests/ui/grid_wpt_anonymous.hpp"), "make_grid_items(") &&
              has(read("tests/ui/grid_wpt_item_text.hpp"), "separate_text("),
          "Keep the anonymous absolute separator reflow in its own host");
  require(has(read("tests/ui/grid_wpt_nested_blocks.hpp"), "bitmap_command(") &&
              has(read("tests/ui/grid_wpt_lane_bitmap.hpp"), "bitmap_command(") &&
              has(read("tests/ui/grid_wpt_bitmap.hpp"), "sample.sampling") &&
              !has(read("tests/ui/grid_wpt_model_blocks.hpp"), "bitmap_command("),
          "Grid and lanes must verify bitmap identity and sampling in one place");
  require(has(read("tests/ui/grid_wpt_retained_blocks.hpp"), "make_grid_items(") &&
              has(read("tests/ui/grid_wpt_model_blocks.hpp"), "retained_blocks(r)") &&
              !has(read("tests/ui/grid_wpt_model_blocks.hpp"), "split_anonymous("),
          "Retain Grid block edits in a dedicated host");
  require(has(read("tests/ui/grid_wpt_model_stale.hpp"), "runtime.set_element_tree(") &&
              has(read("tests/ui/grid_wpt_model_stale.hpp"), "KeyAction::released") &&
              has(read("tests/ui/grid_wpt_stale_document.hpp"), "tree_.append_child(") &&
              has(read("tests/ui/grid_wpt_stale_document.hpp"), "grid.layout_grid(") &&
              !has(read("tests/ui/grid_wpt_model_blocks.hpp"), "WindowRuntime"),
          "Keep Grid keyboard replay and its live document separate from host dispatch");
  require(has(read("tests/ui/grid_wpt_scroll_dispatch.hpp"), "scroll_basis(r, source)") &&
              has(read("tests/ui/grid_wpt_scroll_basis.hpp"), "state.content_size()") &&
              has(read("tests/ui/grid_wpt_scroll_basis.hpp"), "scroller->layout_bounds()"),
          "percentage scroll probes must inspect real descendant extents");
  require(has(read("tests/ui/grid_wpt_alignment.hpp"), "alignment_container(r)") &&
              has(read("tests/ui/grid_wpt_alignment_container.hpp"), "root.block_baseline(") &&
              has(read("tests/ui/grid_wpt_alignment_container.hpp"), "flex_container_baseline(") &&
              has(read("tests/ui/grid_wpt_alignment_scroll.hpp"), "scroll_.set_offset(") &&
              !has(read("tests/ui/grid_wpt_alignment_flex.hpp"), "GridElement"),
          "container baseline tests require live scroll state and an independent flex control");
  require(has(read("tests/ui/grid_wpt_alignment.hpp"), "alignment_line(r, source)") &&
              has(read("tests/ui/grid_wpt_alignment_synthesis.hpp"), "group.layout({})") &&
              has(read("tests/ui/grid_wpt_alignment_inline.hpp"), "root.block_baseline()") &&
              has(read("tests/ui/grid_wpt_alignment_inline.hpp"), "control.paint(list)"),
          "inline baseline probes must compare native Grid exports to an independent line box");
  require(has(read("tests/ui/grid_wpt_alignment.hpp"), "alignment_control(r, source)") &&
              has(read("tests/ui/grid_wpt_alignment_controls.hpp"), "root.layout_grid({})") &&
              has(read("tests/ui/grid_wpt_alignment_controls.hpp"), "item->layout({})") &&
              has(read("tests/ui/grid_wpt_alignment_controls.hpp"), "TextInputElement::layout(input)") &&
              has(read("tests/ui/grid_wpt_alignment_controls.hpp"), "make_unique<ToggleControlElement>") &&
              has(read("tests/ui/grid_wpt_alignment_controls.hpp"), "make_unique<ButtonElement>"),
          "control probes must use native widgets and independently lay out standalone references");
  require(has(read("tests/ui/grid_wpt_boxes.hpp"), "update_subgrid_ratios(root, r, input)") &&
              has(read("tests/ui/grid_wpt_alignment.hpp"), "layout_baseline_pair(root,") &&
              has(read("tests/ui/grid_wpt_subgrid_baselines.hpp"), "class SubgridBaselineRun") &&
              has(read("tests/ui/grid_wpt_subgrid_ratios.hpp"), "root.layout_grid(input)") &&
              has(read("tests/ui/grid_wpt_subgrid_ratios.hpp"), "leaf.set_grid_placement(") &&
              !has(read("tests/ui/grid_wpt_boxes.hpp"), "updated_ratio"),
          "shared-axis ratio changes must flush then mutate the same native Grid tree");
  require(has(read("tests/ui/grid_wpt_boxes.hpp"), "outline_matrix(r, root)") &&
              has(read("tests/ui/grid_wpt_outlines.hpp"), "lane_position_bounds(root)") &&
              !has(read("tests/ui/grid_wpt_abspos.hpp"), "void outline("),
          "nested outline paint must use measured Grid boxes in the shared outline host");
  require(has(read("tests/ui/grid_wpt_item_scroll.hpp"), "reserve_subgrid_scrollbars(") &&
              has(read("tests/ui/grid_wpt_clip.hpp"), "contained_image(cmd.image.bounds, *cmd.clip_rect)") &&
              !has(read("tests/ui/grid_wpt_boxes.hpp"), "reserve_subgrid_scrollbars("),
          "percentage item panels require native gutter reservation and clipped uniform images");
  require(has(read("tests/ui/grid_wpt_position_updates.hpp"), "root.layout_grid(") &&
              has(read("tests/ui/grid_wpt_position_updates.hpp"), "append_child(") &&
              !has(read("tests/ui/grid_wpt_boxes.hpp"), "append_child("),
          "position mutations need the live tree, separate from the WPT dispatcher");
  require(has(read("tests/ui/grid_wpt_inline_strips.hpp"), "grid.block_baseline(") &&
              !has(read("tests/ui/grid_wpt_boxes.hpp"), "grid.block_baseline("),
          "inline subgrid flow belongs to the line host, not Grid dispatch");
  require(has(read("tests/ui/grid_wpt_track_frame.hpp"), "resolved_css(") &&
              has(read("tests/ui/grid_wpt_track_frame.hpp"), "paint(root,") &&
              has(read("tests/ui/grid_wpt_lanes_paint.hpp"), "track_frame(") &&
              has(read("tests/ui/grid_wpt_boxes.hpp"), "track_frame("),
          "paired track getters and paint must use a single native layout snapshot");
  require(has(read("tests/ui/grid_wpt_hit.hpp"), "root.hit_test(") &&
              !has(read("tests/ui/grid_wpt_values.hpp"), "root.hit_test("),
          "hit-test probes must exercise the native element tree in their focused adapter");
  require(has(read("tests/ui/grid_wpt_font_metrics.hpp"), "cgpui::measure_text(") &&
              !has(read("tests/ui/grid_wpt_font_metrics.hpp"), "layout_grid(") &&
              has(read("tests/ui/grid_wpt_labels.hpp"), "run.line_metrics.baseline") &&
              has(read("tests/ui/grid_wpt_values.hpp"), "font_line_metrics(r)"),
          "vertical label baselines need an independent native font measurement");
}

} // namespace framework_checks
