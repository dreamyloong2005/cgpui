#pragma once

#include "../framework_fixes_checks.hpp"
#include "square_checks.hpp"

namespace framework_checks {

inline void check_flex_layout() {
  check_flex_square();
  check_limits({
    {"include/cgpui/ui/flex_style.hpp", 80},
    {"include/cgpui/ui/flex_fragment.hpp", 45},
    {"src/ui/element_flex_fragments.cpp", 95},
    {"tests/ui/flex_fragment_test.cpp", 65},
    {"tests/ui/flex_wpt_print.hpp", 55},
    {"tests/ui/flex_wpt_print_draw.hpp", 45},
    {"tests/ui/flex_wpt_print_image.hpp", 50},
    {"scripts/dev/flex_wpt_support/print_image.py", 100},
    {"scripts/dev/flex_wpt_support/print_gif.py", 95},
    {"scripts/dev/flex_wpt_support/printing.py", 135},
    {"scripts/dev/flex_wpt_support/provenance.py", 70},
    {"tests/ci/flex_wpt_print_test.py", 85},
    {"include/cgpui/ui/flex_table.hpp", 30},
    {"src/ui/element_flex_table.cpp", 45},
    {"src/ui/element_flex_wrapped_extent.cpp", 35},
    {"src/ui/element_flex_ratio.cpp", 55},
    {"tests/ui/flex_host_test.cpp", 95},
    {"tests/ui/flex_image_paint_cases.hpp", 75},
    {"tests/ui/flex_hit_cases.hpp", 55},
    {"tests/ui/flex_collapse_cases.hpp", 70},
    {"tests/ui/flex_nested_baseline_cases.hpp", 55},
    {"tests/ui/flex_wpt_table.hpp", 175},
    {"tests/ui/flex_wpt_table_columns.hpp", 45},
    {"tests/ui/flex_wpt_table_fields.hpp", 55},
    {"tests/ui/flex_wpt_table_rows.hpp", 155},
    {"scripts/dev/flex_wpt_support/geometry_table_rows.py", 80},
    {"tests/ci/flex_wpt_table_rows_test.py", 80},
    {"tests/ui/flex_wpt_table_baseline.hpp", 55},
    {"scripts/dev/flex_wpt_support/geometry_table.py", 105},
    {"scripts/dev/flex_wpt_support/geometry_bitmap.py", 25},
    {"src/ui/element_builder_flex.cpp", 70},
    {"src/ui/element_builder_gaps.cpp", 50},
    {"src/ui/element_flex_style.cpp", 70},
    {"src/ui/element_flex_style_internal.hpp", 25},
    {"src/ui/element_flex_content.cpp", 70},
    {"src/ui/element_flex_layers_internal.hpp", 45},
    {"src/ui/element_flex_layers.cpp", 100},
    {"src/ui/element_flex_paint.cpp", 40},
    {"tests/ui/flex_content_cases.hpp", 100},
    {"tests/ui/flex_text_margin_cases.hpp", 55},
    {"src/ui/element_flex_widget_internal.hpp", 20},
    {"src/ui/element_flex_widget.cpp", 60},
    {"src/ui/element_flex_nested.cpp", 60},
    {"src/ui/element_flex_collapse.cpp", 65},
    {"src/ui/element_flex_baselines.cpp", 140},
    {"src/ui/element_flex_inline_baseline.cpp", 60},
    {"src/ui/element_flex_css_internal.hpp", 95},
    {"src/ui/element_flex_css.cpp", 140},
    {"src/ui/element_flex_measure.cpp", 150},
    {"src/ui/element_flex_basis.cpp", 55},
    {"src/ui/element_flex_constraints.cpp", 120},
    {"tests/ui/flex_wpt_empty_line.hpp", 70},
    {"tests/ui/flex_wpt_runs.hpp", 80},
    {"scripts/dev/flex_wpt_support/anonymous.py", 105},
    {"tests/ci/flex_wpt_anonymous_test.py", 65},
    {"scripts/dev/flex_wpt_support/evaluate.py", 135},
    {"src/ui/element_flex_intrinsic.cpp", 85},
    {"src/ui/element_flex_block.cpp", 150},
    {"src/ui/element_flex_block_box.cpp", 80},
    {"src/ui/element_flex_block_ratio.cpp", 50},
    {"src/ui/element_flex_block_position.cpp", 55},
    {"src/ui/element_flex_containing_block.cpp", 80},
    {"tests/ui/flex_containing_block_test.cpp", 85},
    {"src/ui/element_flex_block_internal.hpp", 45},
    {"tests/ui/flex_absolute_test.cpp", 105},
    {"src/ui/element_flex_dimensions.cpp", 85},
    {"src/ui/element_flex_line_sizes.cpp", 105},
    {"src/ui/element_flex_place.cpp", 115},
    {"src/ui/element_flex_absolute.cpp", 85},
    {"tests/ui/flex_layout_css_test.cpp", 125},
    {"tests/ui/flex_content_test.cpp", 100},
    {"tests/ui/flex_intrinsic_test.cpp", 90},
    {"tests/ui/flex_gap_test.cpp", 55},
    {"tests/ui/flex_empty_line_test.cpp", 60},
    {"scripts/dev/flex_wpt_support/flow_editable.py", 62},
    {"tests/ci/flex_wpt_editable_test.py", 60},
    {"tests/ui/flex_wpt_test.cpp", 80},
    {"tests/ui/flex_wpt_boxes.hpp", 155},
    {"tests/ui/flex_wpt_crash.hpp", 120},
    {"scripts/dev/flex_wpt.py", 75},
    {"scripts/dev/flex_wpt_support/protocol.py", 115},
    {"scripts/dev/flex_wpt_support/box_request.py", 40},
    {"scripts/dev/flex_wpt_support/relayout_requests.py", 25},
    {"scripts/dev/flex_wpt_support/report.py", 90},
    {"scripts/dev/flex_wpt_support/reference_evidence.py", 95},
    {"scripts/dev/flex_wpt_support/panel_evidence.py", 55},
    {"tests/ci/flex_wpt_panel_evidence_test.py", 55},
    {"tests/ci/flex_wpt_evidence_test.py", 85},
  });
  const auto entry = read("src/ui/element_flex_layout.cpp");
  const auto layers = read("src/ui/element_flex_layers.cpp");
  const auto gate = read("scripts/dev/flex_wpt_support/report.py");
  const auto boxes = read("scripts/dev/flex_wpt_support/box_request.py");
  require(has(boxes, "yield from _tree(child)") && !has(boxes, "expected") && !has(boxes, "case["),
          "single-tree serialization must not accept reference data");
  const auto replay = read("scripts/dev/flex_wpt_support/relayout_requests.py");
  require(has(replay, "final[n:]") && !has(replay, "expected") && !has(replay, "case[\"reference\"]"),
          "relayout must not apply mutations to independent sizing probes");
  require(has(gate, "reference_evidence.classify(") && has(gate, "full_inventory_accepted=full and clean and native") &&
              has(read("scripts/dev/flex_wpt_support/reference_evidence.py"), "panel_method(c, passed)") &&
              !has(read("scripts/dev/flex_wpt_support/panel_evidence.py"), "protocol") &&
              !has(read("scripts/dev/flex_wpt_support/reference_evidence.py"), "protocol"),
          "Keep observed native reference pixels separate from passing geometry and synthesized rasters");
  require(has(layers, "isolates(parent)") && has(layers, "p.explicit_zero_z_index") &&
              has(read("src/ui/element_flex_block_layers.cpp"), "isolates(*row)") &&
              has(read("src/ui/element_builder_layout.cpp"), "p.explicit_zero_z_index") &&
              has(read("src/ui/element_builder_grid_options.cpp"), "placement.explicit_zero_z_index"),
          "preserve authored zero z-index separately from relative positioning through item placement");
  require(has(read("src/ui/element_flex_paint.cpp"), "flex_detail::Layers") &&
              has(read("src/ui/element_flex_node.cpp"), "flex_detail::Layers") &&
              has(read("src/ui/element_layer_ordering.cpp"), "flex_detail::Layers::active(") &&
              !has(read("src/ui/element_stack_paint.cpp"), "FlexElement::paint") &&
              has(layers, "plain_block(") && !has(layers, "PaintCommand") &&
              has(read("src/ui/element_flex_absolute.cpp"), "place_block("),
          "share native Flex stacking across paint and hit tests; keep normal flow layout out of paint");
  const auto host = read("src/ui/element_flex_css.cpp");
  const auto widget = read("src/ui/element_flex_widget.cpp");
  require(has(widget, "ImageBox::placed(") && has(widget, "resolve_edges(") &&
              has(read("src/ui/element_flex_block_position.cpp"), "ImageBox::placed(node, cb.inline_basis)") &&
              has(read("src/ui/element_image_layout.cpp"), "flex_padding_.reset()") &&
              !has(read("include/cgpui/ui/element_image_nodes.hpp"), "_internal.hpp"),
          "Resolve CSS image padding during Flex placement, never during widget painting");
  require(has(widget, "GridIntrinsicMeasurement") && has(widget, "LabelElement") &&
              has(read("src/ui/element_flex_line_sizes.cpp"), "widget_constraints(") &&
              has(read("src/ui/element_flex_block_position.cpp"), "TextBox::placed(") &&
              !has(read("include/cgpui/ui/element_text_nodes.hpp"), "_internal.hpp"),
          "Keep text widget margin-box conversion private to CSS Flex placement and measurement");
  require(has(entry, "flex_detail::layout_css(") && !has(entry, "break_lines(") &&
              has(host, "sized_lines(") && has(host, "place_lines(") &&
              has(read("src/ui/element_flex_collapse.cpp"), "break_lines(") &&
              has(read("src/ui/element_flex_line_sizes.cpp"), "resolve_lengths(") &&
              has(read("src/ui/element_flex_place.cpp"), "place_layout("),
          "CSS Flex must resolve actual native lines, then place the live subtree");
  const auto adapter = read("tests/ui/flex_wpt_boxes.hpp");
  const auto print = read("tests/ui/flex_wpt_print.hpp");
  const auto drawing = read("tests/ui/flex_wpt_print_draw.hpp");
  require(has(print, "cgpui::flex_fragment_flow(") && has(print, "i < flow->page_count") &&
              has(print, "cgpui::paint_flex_fragment(") && has(print, "print_draw(") &&
              has(drawing, "cmd.clip_rect") && has(drawing, "cmd.metadata.transform") &&
              has(drawing, "cmd.solid_rect") && has(drawing, "fill.color") &&
              has(read("tests/ui/flex_wpt_print_image.hpp"), "PaintCommandKind::image") &&
              !has(print, "expected") && !has(print, "layout_bounds()") &&
              !has(read("scripts/dev/flex_wpt_support/printing.py"), "case[\"ink\"]") &&
              !has(read("include/cgpui/ui/flex_fragment.hpp"), "_internal.hpp"),
          "print comparisons must use native page draws, transforms, colours and clips");
  require(has(read("tests/ui/flex_wpt_table.hpp"), "columns.width(") &&
              has(read("src/ui/element_flex_measure.cpp"), "table_content(") &&
              has(read("src/ui/element_flex_table.cpp"), "flex_table_metrics(") &&
              !has(read("tests/ui/flex_wpt_table.hpp"), "expected") &&
              !has(read("tests/ui/flex_wpt_table.hpp"), "resolve_lengths("),
          "table host measures cells; CSS flex owns sizing and allocation");
  require(has(adapter, "FlexElement>") && has(adapter, "tree->layout(") &&
              has(adapter, "layout_bounds()") && !has(adapter, "resolve_lengths(") &&
              !has(adapter, "expected") && !has(adapter, "_internal.hpp") &&
              !has(read("include/cgpui/ui/flex_style.hpp"), "_internal.hpp"),
          "measure Flex through the public element tree without passing expectations");
  require(has(read("tests/ui/mcpp.toml"), "flex_wpt_test.cpp") &&
              has(read("scripts/dev/flex_wpt_support/corpus.py"), "css/css-flexbox") &&
              has(read("scripts/dev/flex_wpt.py"), "full_inventory_accepted"),
          "retain the independent Flexbox WPT gate");
}

} // namespace framework_checks
