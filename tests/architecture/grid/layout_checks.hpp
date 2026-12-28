#pragma once

#include "../framework_fixes_checks.hpp"
#include "fragmentation_checks.hpp"
#include "sizing_checks.hpp"
#include "baseline_checks.hpp"
#include "flex_edges_checks.hpp"
#include "placement_checks.hpp"
namespace framework_checks {

inline void check_grid_layout() {
  check_grid_fragmentation();
  check_grid_sizing();
  check_grid_baselines();
  check_grid_flex_edges();
  check_grid_placement();
  check_limits({
    {"src/ui/element_builder_grid.cpp", 120},
    {"src/ui/element_builder_grid_names.cpp", 80},
    {"src/ui/element_builder_grid_options.cpp", 130},
    {"src/ui/element_builder_grid_alignment.cpp", 45},
    {"src/ui/element_flex_cross.cpp", 60},
    {"src/ui/element_flex_stretch.cpp", 85},
    {"src/ui/element_grid_alignment.cpp", 135},
    {"tests/ui/grid_auto_margin_overflow_test.cpp", 70},
    {"tests/ui/grid_inherited_feedback_test.cpp", 95},
    {"tests/ui/grid_wrap_feedback_test.cpp", 85},
    {"src/ui/element_grid_feedback.cpp", 60},
    {"src/ui/element_grid_feedback_internal.hpp", 22},
    {"src/ui/element_grid_area_minimum.cpp", 45},
    {"src/ui/element_grid_areas.cpp", 115},
    {"src/ui/element_grid_baseline_metrics.cpp", 110},
    {"tests/ui/grid_percentage_baseline_test.cpp", 100},
    {"src/ui/element_grid_baselines.cpp", 95},
    {"src/ui/element_grid_block_intrinsic.cpp", 65},
    {"src/ui/element_grid_constraints.cpp", 110},
    {"src/ui/element_grid_container_baselines.cpp", 100},
    {"src/ui/element_grid_container_box.cpp", 30},
    {"src/ui/element_grid_container_limits.cpp", 95},
    {"src/ui/element_grid_container_ratio.cpp", 75},
    {"src/ui/element_grid_container_style.cpp", 65},
    {"src/ui/element_grid_containment.cpp", 60},
    {"src/ui/element_grid_content.cpp", 65},
    {"src/ui/element_grid_content_baseline.cpp", 90},
    {"src/ui/element_grid_content_sizes.cpp", 85},
    {"src/ui/element_grid_descendant_image.cpp", 75},
    {"src/ui/element_grid_dimensions.cpp", 100},
    {"src/ui/element_grid_distribution.cpp", 95},
    {"src/ui/element_grid_edges.cpp", 70},
    {"src/ui/element_grid_fieldset.cpp", 95},
    {"src/ui/element_grid_flex.cpp", 95},
    {"src/ui/element_grid_flex_item.cpp", 100},
    {"src/ui/element_grid_image.cpp", 90},
    {"src/ui/element_grid_interpolation.cpp", 130},
    {"src/ui/element_grid_interpolation_tracks.cpp", 115},
    {"src/ui/element_grid_intrinsic.cpp", 150},
    {"src/ui/element_grid_item_sizes.cpp", 45},
    {"src/ui/element_grid_keyword_limits.cpp", 60},
    {"src/ui/element_grid_keyword_style_internal.hpp", 30},
    {"src/ui/element_grid_layout.cpp", 150},
    {"src/ui/element_grid_limits.cpp", 105},
    {"src/ui/element_grid_lines.cpp", 100},
    {"src/ui/element_grid_orthogonal.cpp", 80},
    {"src/ui/element_grid_overflow.cpp", 100},
    {"src/ui/element_grid_ratio.cpp", 85},
    {"src/ui/element_grid_ratio_transfer.cpp", 60},
    {"tests/ui/grid_ratio_bounds_test.cpp", 95},
    {"src/ui/element_grid_repeat.cpp", 65},
    {"src/ui/element_grid_scrollport.cpp", 100},
    {"src/ui/element_grid_signed_margins.cpp", 48},
    {"src/ui/element_grid_sizing.cpp", 170},
    {"src/ui/element_grid_snapshot.cpp", 105},
    {"src/ui/element_grid_spans.cpp", 200},
    {"src/ui/element_grid_subgrid.cpp", 130},
    {"src/ui/element_grid_subgrid_axis.cpp", 120},
    {"src/ui/element_grid_subgrid_edges.cpp", 95},
    {"src/ui/element_grid_subgrid_names.cpp", 115},
    {"src/ui/element_grid_subgrid_scroll.cpp", 55},
    {"src/ui/element_grid_subgrid_span.cpp", 85},
    {"src/ui/element_grid_template.cpp", 110},
    {"src/ui/element_grid_text.cpp", 75},
    {"src/ui/element_grid_tracks.cpp", 160},
    {"src/ui/element_grid_visual.cpp", 42},
    {"src/ui/element_grid_zoom.cpp", 95},
    {"src/ui/grid_math.cpp", 140},
    {"src/ui/svg_resource_observers.cpp", 85},
    {"tests/ui/grid_area_minimum_test.cpp", 145},
    {"tests/ui/grid_baseline_edges_test.cpp", 100},
    {"tests/ui/grid_subgrid_baseline_context_test.cpp", 100},
    {"tests/ui/grid_baseline_fallback_test.cpp", 100},
    {"tests/ui/grid_block_intrinsic_test.cpp", 80},
    {"tests/ui/grid_container_ratio_test.cpp", 100},
    {"tests/ui/grid_content_baseline_test.cpp", 115},
    {"tests/ui/grid_flex_remeasure_test.cpp", 110},
    {"tests/ui/grid_item_inline_size_test.cpp", 65},
    {"tests/ui/grid_keyword_relayout_test.cpp", 60},
    {"tests/ui/grid_spanning_contribution_test.cpp", 75},
  });
  const auto layout = read("include/cgpui/ui/grid_layout.hpp");
  require(has(read("src/ui/element_grid_containment.cpp"), "GridTemplate::shares_axis(") &&
              has(read("src/ui/grid_css_containment.cpp"), "void containment(") &&
              has(read("src/ui/element_grid_template.cpp"), "shares_axis(") &&
              has(read("src/ui/element_grid_subgrid.cpp"), "shares_axis(") &&
              has(read("src/ui/element_grid_lane_shared.cpp"), "layout_subgridded_grid_lanes(") &&
              has(layout, "grid_used_tracks.hpp") &&
              has(read("include/cgpui/ui/grid_used_tracks.hpp"), "grid_shared_tracks.hpp"),
          "containment resolves sharing before projection; lane packing consumes native shared tracks");
  require(has(read("include/cgpui/ui/image_source.hpp"), "ImageIntrinsicSize") &&
              has(read("src/ui/image_source.cpp"), "ImageSource::with_intrinsic_size(") &&
              has(read("tests/ui/grid_wpt_vector_image.hpp"), "with_intrinsic_size("),
          "image intrinsic size metadata is independent of backend allocation");
  require(has(read("src/ui/element_grid_zoom.cpp"), "unzoom_grid_tracks(") &&
              has(read("tests/ui/grid_wpt_zoom.hpp"), "zoom_grid_template(") &&
              !has(read("tests/ui/grid_wpt_values.hpp"), "zoom_grid_template("),
          "Grid zoom scales absolute terms outside the WPT dispatcher");
  require(has(read("src/ui/element_grid_visual.cpp"), "border_bounds(") &&
              has(read("src/ui/element_style_paint.cpp"), "grid_detail::containment_clip(") &&
              has(read("src/ui/element_style_nodes.cpp"), "grid_detail::containment_clip(") &&
              has(read("src/ui/element_style_paint.cpp"), "grid_detail::border_bounds(") &&
              has(read("src/ui/element_style_nodes.cpp"), "grid_detail::border_bounds("),
          "Grid paint and hit testing must share the border box");
  require(has(read("src/ui/element_grid_fieldset.cpp"), "std::make_unique<GridElement>") &&
              has(read("src/ui/element_grid_intrinsic.cpp"), "field->content()") &&
              has(read("src/ui/element_grid_subgrid_scroll.cpp"), "reserve_subgrid_scrollbars(") &&
              has(read("tests/ui/grid_wpt_fieldset.hpp"), "GridFieldsetElement") &&
              has(read("tests/ui/grid_wpt_gutter_panel.hpp"), "reserve_subgrid_scrollbars(") &&
              has(read("tests/ui/grid_wpt_boxes.hpp"), "host_layout(") &&
              !has(read("tests/ui/grid_wpt_boxes.hpp"), "GridFieldsetElement"),
          "anonymous fieldset layout and subgrid gutters belong in native Grid, not WPT dispatch");
  require(has(read("include/cgpui/ui/grid_scrollport.hpp"), "layout_grid_scrollport(") &&
              has(read("src/ui/element_grid_scrollport.cpp"), "root.layout_grid(") &&
              has(read("tests/ui/grid_wpt_scrollport.hpp"), "layout_grid_scrollport(") &&
              has(read("tests/ui/grid_wpt_scrollport.hpp"), "ScrollElement port(") &&
              !has(read("tests/ui/grid_wpt_boxes.hpp"), "layout_grid_scrollport("),
          "classic overflow reflow belongs in native Grid, viewport replay in the focused driver");
  require(has(read("src/ui/element_grid_area_minimum.cpp"), "float area_minimum(") &&
              has(read("src/ui/element_grid_lane_item.cpp"), "grid_detail::area_minimum(") &&
              has(read("src/ui/element_grid_content_sizes.cpp"), "area_minimum(") &&
              has(read("src/ui/element_grid_keyword_style_internal.hpp"), "class KeywordStyle") &&
              has(read("src/ui/grid_css_item_minimum.cpp"), "bool item_minimum("),
          "area-relative floors must use the same outer size math for both Grid and lane boxes");
  require(has(read("src/ui/element_grid_keyword_limits.cpp"), "float keyword_maximum(") &&
              has(read("src/ui/element_grid_lane_item.cpp"), "grid_detail::keyword_maximum(") &&
              has(read("src/ui/element_grid_content_sizes.cpp"), "keyword_maximum(") &&
              !has(read("include/cgpui/ui/grid_item_limits.hpp"), "std::clamp("),
          "Grid and premeasured lanes must share intrinsic item caps");
  require(has(read("include/cgpui/ui/grid_intrinsic.hpp"), "enum class GridBaselineKind") &&
              has(read("src/ui/element_grid_intrinsic.cpp"), "return grid_baseline(size, scale, last, width)") &&
              has(read("src/ui/element_grid_container_baselines.cpp"), "custom->grid_alignment_baseline("),
          "the Grid context selects the alignment baseline while retaining single-baseline widgets");
  const auto metrics = read("src/ui/element_grid_baseline_metrics.cpp");
  require(has(read("tests/ui/mcpp.toml"), "grid_percentage_baseline_test.cpp") &&
              has(read("src/ui/element_grid_baseline_space.cpp"), "item_baseline(e, used, c.local_last") &&
              has(metrics, "const auto& context = *baseline_root_[width]") &&
              has(metrics, "context.item_baseline(") && has(metrics, "context.synthesize_baseline(") &&
              has(read("src/ui/element_grid_subgrid.cpp"), "nested.record_baseline("),
          "subgrid projection must use its physical track owner's baseline context");
  require(has(read("src/ui/element_grid_flex_item.cpp"), "grid_flex_hypothetical_size(") &&
              has(read("tests/ui/grid_wpt_lane_flex.hpp"), "grid_flex_hypothetical_size(") &&
              !has(read("tests/ui/grid_wpt_boxes.hpp"), "grid_flex_hypothetical_size("),
          "Grid as flex item must use native sizing outside the WPT dispatcher");
  require(has(read("src/ui/element_grid_container_style.cpp"), "Style container_style(") &&
              !has(read("src/ui/element_grid_template.cpp"), "Style container_style("),
          "Grid container sizing must be separate from template expansion");
  require(has(read("src/ui/element_grid_container_box.cpp"), "grid_detail::resolve_edges(") &&
              has(read("tests/ui/grid_wpt_model_blocks.hpp"), "grid_container_edges(") &&
              !has(read("include/cgpui/ui/grid_container_box.hpp"), "grid_detail::"),
          "ordinary block hosts must use native Grid percentage edges");
  require(has(read("src/ui/element_grid_container_ratio.cpp"), "void resolve_container_ratio(") &&
              has(read("src/ui/element_grid_container_style.cpp"), "resolve_container_ratio(grid,") &&
              has(read("src/ui/element_grid_dimensions.cpp"), "transfer_ratio(limits,") &&
              has(read("src/ui/element_grid_ratio_transfer.cpp"), "void transfer_ratio(") &&
              has(read("src/ui/element_grid_constraints.cpp"), "transfer_ratio(") &&
              has(read("tests/ui/mcpp.toml"), "grid_ratio_bounds_test.cpp") &&
              has(read("src/ui/element_grid_subgrid.cpp"), "widths.area(") &&
              has(read("tests/ui/grid_wpt_shrinkwrap.hpp"), "node->layout_grid(") &&
              !has(read("tests/ui/grid_wpt_shrinkwrap.hpp"), "transfer_ratio("),
          "container aspect ratios belong to intrinsic Grid sizing, not the WPT float host");
  require(has(read("src/ui/element_grid_content.cpp"), "grid_anonymous_text(") &&
              has(read("tests/ui/grid_wpt_content_flow.hpp"), "make_grid_items(") &&
              !has(read("tests/ui/grid_wpt_boxes.hpp"), "make_grid_items(") &&
              !has(read("include/cgpui/ui/grid_content.hpp"), "LabelElement("),
          "Grid content generation belongs in its own leaf");
  require(has(read("src/ui/element_grid_text.cpp"), "GridTextColors grid_text_first_colors(") &&
              has(read("tests/ui/grid_wpt_first_text.hpp"), "grid_text_first_colors(") &&
              has(read("tests/ui/grid_wpt_paragraph.hpp"), "list.fill_text(") &&
              !has(read("tests/ui/grid_wpt_boxes.hpp"), "grid_text_first_colors("),
          "Grid first-line ink belongs to native formatting scopes, not to the WPT dispatcher");
  require(has(read("include/cgpui/ui/element_image_nodes.hpp"), "void set_source(") &&
              has(read("src/ui/element_image_nodes.cpp"), "ImageElement::set_source(") &&
              has(read("tests/ui/grid_wpt_image_change.hpp"), "target->set_source("),
          "Grid image reflow requires a retained native element and an independent WPT driver");
  require(has(read("src/ui/element_grid_ratio.cpp"), "GridAlign probe_alignment(") &&
              has(read("src/ui/element_grid_layout.cpp"), "probe_alignment(") &&
              has(read("src/ui/element_grid_subgrid.cpp"), "probe_alignment(") &&
              has(read("tests/ui/grid_wpt_clip.hpp"), "clipped_fill(") &&
              has(read("tests/ui/grid_wpt_paint.hpp"), "clipped_fill(cmd)"),
          "shared-row ratio measurement and exact native paint clips need focused implementations");
  require(has(read("src/ui/svg_resource_observers.cpp"), "SvgResourceObservers::invalidate(") &&
              !has(read("src/ui/svg_resource_observers.cpp"), "grid_wpt") &&
              has(read("tests/ui/grid_wpt_svg_resources.hpp"), "SvgResourceObservers::bind(") &&
              has(read("tests/ui/grid_wpt_svg_observers.hpp"), "data.insert_text(") &&
              !has(read("tests/ui/grid_wpt_host_dispatch.hpp"), "SvgResourceObservers::") &&
              has(read("tests/ui/mcpp.toml"), "grid_wpt_svg_observers_test.cpp"),
          "document resource observers are independent of the native Grid crash adapter");
}

} // namespace framework_checks
