#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_grid_interfaces() {
  check_limits({
    {"include/cgpui/ui/element_grid.hpp", 75},
    {"include/cgpui/ui/grid_alignment.hpp", 25},
    {"include/cgpui/ui/grid_breaks.hpp", 25},
    {"include/cgpui/ui/grid_container_box.hpp", 25},
    {"include/cgpui/ui/grid_containment.hpp", 32},
    {"include/cgpui/ui/grid_content.hpp", 35},
    {"include/cgpui/ui/grid_display.hpp", 25},
    {"include/cgpui/ui/grid_fieldset.hpp", 40},
    {"include/cgpui/ui/grid_flex_item.hpp", 40},
    {"include/cgpui/ui/grid_intrinsic.hpp", 32},
    {"include/cgpui/ui/grid_item_box.hpp", 50},
    {"include/cgpui/ui/grid_item_limits.hpp", 25},
    {"include/cgpui/ui/grid_layout.hpp", 65},
    {"include/cgpui/ui/grid_placement.hpp", 55},
    {"include/cgpui/ui/grid_position_offsets.hpp", 30},
    {"include/cgpui/ui/grid_positioning_host.hpp", 25},
    {"include/cgpui/ui/grid_scrollport.hpp", 40},
    {"include/cgpui/ui/grid_shared_tracks.hpp", 25},
    {"include/cgpui/ui/grid_subgrid_scroll.hpp", 35},
    {"include/cgpui/ui/grid_template.hpp", 90},
    {"include/cgpui/ui/grid_text.hpp", 45},
    {"include/cgpui/ui/grid_track.hpp", 85},
    {"include/cgpui/ui/grid_used_tracks.hpp", 25},
    {"include/cgpui/ui/grid_writing_mode.hpp", 20},
    {"include/cgpui/ui/grid_zoom.hpp", 25},
    {"src/ui/grid_resolved_shorthand.cpp", 55},
    {"tests/ui/grid_resolved_shorthand_test.cpp", 105},
    {"src/ui/element_grid_writing_mode.cpp", 20},
    {"src/ui/grid_writing_mode.cpp", 30},
    {"tests/ui/grid_sideways_test.cpp", 110},
    {"tests/ui/grid_upright_test.cpp", 105},
    {"include/cgpui/ui/svg_resource_observers.hpp", 55},
    {"src/ui/element_flex_cross_internal.hpp", 25},
    {"src/ui/element_flex_stretch_internal.hpp", 35},
    {"src/ui/element_grid_content_baseline_internal.hpp", 15},
    {"src/ui/element_grid_descendant_image_internal.hpp", 30},
    {"src/ui/element_grid_fieldset_internal.hpp", 20},
    {"src/ui/element_grid_flow_internal.hpp", 15},
    {"src/ui/element_grid_host_layers_internal.hpp", 45},
    {"src/ui/element_grid_internal.hpp", 90},
    {"src/ui/element_grid_interpolation_internal.hpp", 40},
    {"src/ui/element_grid_layout_internal.hpp", 78},
    {"src/ui/element_grid_limits_internal.hpp", 30},
    {"src/ui/element_grid_model_internal.hpp", 100},
    {"src/ui/element_grid_position_internal.hpp", 30},
    {"src/ui/element_grid_ratio_internal.hpp", 30},
    {"src/ui/element_grid_static_area_internal.hpp", 15},
    {"src/ui/element_grid_subgrid_internal.hpp", 50},
    {"src/ui/element_grid_visual_internal.hpp", 22},
    {"src/ui/grid_limits_internal.hpp", 20},
    {"src/ui/grid_math_internal.hpp", 30},
  });
  const auto grid = read("include/cgpui/ui/element_grid.hpp");
  const auto css = read("include/cgpui/ui/grid_css.hpp");
  const auto layout = read("include/cgpui/ui/grid_layout.hpp");
  const auto resolved = read("src/ui/grid_resolved_shorthand.cpp");
  require(has(read("src/ui/element_grid_breaks.cpp"), "GridLayout::break_points(") &&
              has(read("tests/ui/grid_wpt_pages.hpp"), "state.fragments(") &&
              !has(read("tests/ui/grid_wpt_host_dispatch.hpp"), ".fragments(") &&
              has(read("src/ui/grid_css_breaks.cpp"), "GridBreak fragmentation(") &&
              has(read("include/cgpui/ui/grid_used_tracks.hpp"), "struct GridUsedTracks") &&
              !has(layout, "struct GridUsedTracks"),
          "Grid break targeting, parsing and track data have independent owners");
  require(has(grid, "cgpui/ui/grid_layout.hpp") && has(grid, "cgpui/ui/grid_css.hpp") &&
              !has(css, "_internal.hpp") && !has(layout, "_internal.hpp") &&
              !has(css, "struct Token") && !has(layout, "GridLayout::fragments(") &&
              has(read("src/ui/grid_css.cpp"), "parse_grid_template(") &&
              has(css, "grid_computed_value(") &&
              has(read("src/ui/grid_css_inheritance.cpp"), "grid_computed_value(") &&
              has(read("src/ui/element_grid_snapshot.cpp"), "GridElement::layout_grid(") &&
              has(resolved, "GridLayout::resolved_template_css(") && has(resolved, "GridLayout::resolved_grid_css(") &&
              has(resolved, "layout.columns.resolved_css()") && has(resolved, "layout.rows.resolved_css()") &&
              !has(read("src/ui/element_grid_snapshot.cpp"), "grid_css_value(") &&
              has(read("tests/ui/grid_wpt_boxes.hpp"), "result.resolved_grid_css(") &&
              !has(layout, "GridLayout::resolved_template_css(") &&
              has(read("src/ui/element_grid_overflow.cpp"), "Layout::scroll_size(") &&
              has(read("src/ui/element_grid_overflow.cpp"), "transform_clip_rect_to_framebuffer_aabb(") &&
              has(read("src/ui/element_grid_fragments.cpp"), "GridLayout::fragments(") &&
              has(read("src/ui/element_grid_interpolation.cpp"), "interpolate_grid("),
          "Grid syntax, used values, fragmentation and interpolation have separate owners");
  const auto containers = read("include/cgpui/ui/element_containers.hpp");
  require(has(containers, "cgpui/ui/element_grid.hpp") &&
              !has(containers, "class GridElement") &&
              !has(grid, "element_grid_internal.hpp") &&
              !has(grid, "GridElement::layout(") &&
              has(grid, "layout(LayoutInput input) const override;") &&
              has(read("src/ui/element_grid_layout.cpp"), "GridElement::layout(") &&
              has(read("src/ui/element_grid_placement.cpp"), "Plan place_items(") &&
              has(read("src/ui/element_grid_tracks.cpp"), "Axis::fit(") &&
              has(read("src/ui/element_builder_grid.cpp"), "ElementBuilder::grid("),
          "grid layout, placement, tracks and builder have separate owners");
  const auto grid_template = read("include/cgpui/ui/grid_template.hpp");
  require(has(read("src/ui/element_grid_model_internal.hpp"), "grid_limits_internal.hpp") &&
              has(read("src/ui/grid_css_tracks.cpp"), "grid_limits_internal.hpp"),
          "line-name expansion and track placement must share grid size limits");
  require(has(grid_template, "cgpui/ui/grid_track.hpp") &&
              !has(grid_template, "_internal.hpp") &&
              !has(grid_template, "GridTemplate::css(") &&
              !has(grid, "struct GridTrack") &&
              has(read("src/ui/element_grid_subgrid.cpp"), "Layout::subgrid_contributions(") &&
              has(read("src/ui/element_grid_sizing.cpp"), "Axis::measure(") &&
              has(read("src/ui/element_grid_positioned.cpp"), "Layout::position_out_of_flow(") &&
              has(read("src/ui/element_grid_relative_item.cpp"), "Layout::position_in_item(") &&
              !has(read("tests/ui/grid_wpt_relative_item.hpp"), "layout(") &&
              has(read("src/ui/element_grid_position_alignment.cpp"), "PositionedAxis::position(") &&
              has(read("src/ui/element_grid_areas.cpp"), "valid_grid_areas(") &&
              has(read("src/ui/element_grid_absolute.cpp"), "Layout::position_absolute("),
          "grid public declarations must stay independent of the private sizing model");
}

} // namespace framework_checks
