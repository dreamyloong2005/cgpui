#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_grid_lanes() {
  check_limits({
    {"include/cgpui/ui/grid_lane_container_baseline.hpp", 25},
    {"include/cgpui/ui/grid_lane_containment.hpp", 40},
    {"include/cgpui/ui/grid_lane_geometry.hpp", 45},
    {"include/cgpui/ui/grid_lane_image.hpp", 35},
    {"include/cgpui/ui/grid_lane_inheritance.hpp", 40},
    {"include/cgpui/ui/grid_lane_item.hpp", 50},
    {"include/cgpui/ui/grid_lane_ratio.hpp", 25},
    {"include/cgpui/ui/grid_lane_scrollport.hpp", 35},
    {"include/cgpui/ui/grid_lane_style.hpp", 30},
    {"include/cgpui/ui/grid_lane_subgrid.hpp", 40},
    {"include/cgpui/ui/grid_lanes.hpp", 75},
    {"src/ui/element_grid_lane_absolute.cpp", 115},
    {"src/ui/element_grid_lane_alignment.cpp", 105},
    {"src/ui/element_grid_lane_baselines.cpp", 150},
    {"src/ui/element_grid_lane_baselines_internal.hpp", 65},
    {"src/ui/element_grid_lane_container_baseline.cpp", 50},
    {"src/ui/element_grid_lane_containment.cpp", 75},
    {"src/ui/element_grid_lane_distribution.cpp", 45},
    {"src/ui/element_grid_lane_distribution_internal.hpp", 18},
    {"src/ui/element_grid_lane_element.cpp", 150},
    {"src/ui/element_grid_lane_geometry.cpp", 135},
    {"src/ui/element_grid_lane_image.cpp", 105},
    {"src/ui/element_grid_lane_inheritance.cpp", 140},
    {"src/ui/element_grid_lane_item.cpp", 160},
    {"src/ui/element_grid_lane_occupancy.cpp", 55},
    {"src/ui/element_grid_lane_orthogonal.cpp", 65},
    {"src/ui/element_grid_lane_orthogonal_internal.hpp", 25},
    {"src/ui/element_grid_lane_overflow.cpp", 85},
    {"src/ui/element_grid_lane_overflow_internal.hpp", 20},
    {"src/ui/element_grid_lane_place.cpp", 48},
    {"src/ui/element_grid_lane_projection.cpp", 100},
    {"src/ui/element_grid_lane_ratio.cpp", 75},
    {"src/ui/element_grid_lane_scrollport.cpp", 80},
    {"src/ui/element_grid_lane_shared.cpp", 85},
    {"src/ui/element_grid_lane_shared_baselines.cpp", 85},
    {"src/ui/element_grid_lane_snapshot.cpp", 70},
    {"src/ui/element_grid_lane_snapshot_internal.hpp", 25},
    {"src/ui/element_grid_lane_subgrid.cpp", 110},
    {"src/ui/element_grid_lane_tracks.cpp", 120},
    {"src/ui/element_grid_lane_tracks_internal.hpp", 30},
    {"src/ui/element_grid_lane_transfer.cpp", 110},
    {"src/ui/element_grid_lane_transfer_internal.hpp", 30},
    {"src/ui/element_grid_lanes.cpp", 140},
    {"src/ui/element_grid_lanes_internal.hpp", 45},
    {"src/ui/element_grid_lanes_placement.cpp", 140},
    {"src/ui/element_grid_lanes_sizing.cpp", 145},
    {"src/ui/element_grid_lanes_style.cpp", 85},
    {"tests/ui/grid_lane_baseline_alignment_test.cpp", 90},
    {"tests/ui/grid_lane_container_baseline_test.cpp", 90},
    {"tests/ui/grid_lane_content_baseline_test.cpp", 80},
    {"tests/ui/grid_lane_fit_test.cpp", 80},
    {"tests/ui/grid_lane_orthogonal_test.cpp", 85},
    {"tests/ui/grid_lane_repeat_sizing_test.cpp", 65},
    {"tests/ui/grid_lane_repeat_test.cpp", 95},
    {"tests/ui/grid_lane_reverse_scroll_test.cpp", 85},
    {"tests/ui/grid_lane_signed_margin_test.cpp", 70},
    {"tests/ui/grid_lane_subgrid_baseline_test.cpp", 95},
    {"tests/ui/grid_lane_transfer_test.cpp", 110},
  });
  require(has(read("include/cgpui/ui/grid_lanes.hpp"), "layout_grid_lanes(") &&
              has(read("src/ui/element_grid_lane_subgrid.cpp"), "arrange_lane_children(") &&
              has(read("src/ui/element_grid_lane_subgrid.cpp"), "Layout::subgrid_contributions(") &&
              has(read("src/ui/element_grid_lane_geometry.cpp"), "positioned_edges(") &&
              has(read("src/ui/element_grid_lane_scrollport.cpp"), "grid_lane_scroll_size(") &&
              has(read("src/ui/element_grid_lane_overflow.cpp"), "fit_lane_tracks(") &&
              has(read("tests/ui/grid_wpt_lane_overflow.hpp"), "layout_grid_scrollport(") &&
              has(read("tests/ui/grid_wpt_lane_nested_scroll.hpp"), "reserve_subgrid_scrollbars(") &&
              has(read("tests/ui/grid_wpt_glyph_label.hpp"), "font.family = b.default_family") &&
              has(read("tests/ui/grid_wpt_lane_scrollport.hpp"), "layout_grid_lane_scrollport(") &&
              has(read("tests/ui/grid_wpt_scrollport_paint.hpp"), "push_clip(") &&
              has(read("src/ui/element_grid_lane_place.cpp"), "Layout::resolve_item_edges(") &&
              has(read("src/ui/element_grid_lane_element.cpp"), "resolve_lane_edges(") &&
              has(read("src/ui/element_grid_signed_margins.cpp"), "Layout::fit_signed_margins(") &&
              has(read("tests/ui/grid_wpt_lane_flow.hpp"), "layout_grid_lane_boxes(") &&
              has(read("src/ui/element_grid_lane_item.cpp"), "resolve_lane_transfers(") &&
              has(read("src/ui/element_grid_lane_transfer.cpp"), "transfer_ratio(") &&
              has(read("tests/ui/grid_wpt_lane_minmax_image.hpp"), "layout_grid_lane_boxes(") &&
              !has(read("tests/ui/grid_wpt_lane_minmax_image.hpp"), "aspect_ratio.reset(") &&
              has(read("src/ui/element_grid_lane_inheritance.cpp"), "inherit_axis(") &&
              has(read("src/ui/element_grid_lane_snapshot.cpp"), "finish_lanes(") &&
              has(read("src/ui/element_grid_lane_alignment.cpp"), "align_stacking(") &&
              has(read("src/ui/element_grid_lane_distribution.cpp"), "stacking_origin(") &&
              has(read("include/cgpui/ui/grid_lane_subgrid.hpp"), "layout_grid_lane_subgrids(") &&
              has(read("src/ui/grid_css_lanes.cpp"), "lane_property(") &&
              has(read("src/ui/grid_css_lanes_shorthand.cpp"), "lane_shorthand(") &&
              has(read("src/ui/element_grid_lanes_sizing.cpp"), "hypothetical_sizes(") &&
              has(read("src/ui/element_grid_lanes_placement.cpp"), "stack_lanes("),
          "Grid Lanes intrinsic sizing and stacking are separate modules");
  require(has(read("src/ui/element_grid_lane_element.cpp"), "Layout::run_lane_element(") &&
              has(read("src/ui/element_grid_lane_element.cpp"), "stack_lanes(") &&
              has(read("src/ui/element_grid_dimensions.cpp"), "run_lane_element(true)") &&
              has(read("src/ui/element_grid_layout.cpp"), "run_lane_element(false)") &&
              !has(read("src/ui/element_grid_layout.cpp"), "stack_lanes("),
          "nested Grid Lanes must measure at the chosen breadth inside their own module");
  require(has(read("src/ui/element_grid_lane_element.cpp"), "lane_baseline_items(") &&
              has(read("src/ui/element_grid_lane_shared_baselines.cpp"), "Layout::subgrid_contributions(") &&
              has(read("src/ui/element_grid_lane_shared_baselines.cpp"), "record_baseline("),
          "project actual subgrid baseline participants in the shared-axis lane module");
  require(has(read("src/ui/element_grid_lane_element.cpp"), "LaneInlineProbe") &&
              has(read("src/ui/element_grid_lane_orthogonal.cpp"), "stack_lanes(") &&
              !has(read("src/ui/element_grid_lane_orthogonal_internal.hpp"), "stack_lanes("),
          "isolate orthogonal intrinsic contributions and reuse lane packing");
  require(has(read("src/ui/element_grid_lane_element.cpp"), "element_lane_tracks(") &&
              has(read("src/ui/element_grid_lane_tracks.cpp"), "measure_lane_tracks(") &&
              has(read("src/ui/element_grid_lanes.cpp"), "grid_detail::measure_lane_tracks(") &&
              has(read("src/ui/element_grid_lanes.cpp"), "lane_occupancy(") &&
              has(read("src/ui/element_grid_lane_occupancy.cpp"), "Plan lane_occupancy(") &&
              !has(read("src/ui/element_grid_lane_tracks.cpp"), "repeat_tracks("),
          "live and premeasured lane trees must share the track sizing and occupancy algorithms");
  require(has(read("src/ui/element_grid_lane_containment.cpp"), "layout_size_contained_grid_lanes(") &&
              has(read("tests/ui/grid_wpt_lane_containment.hpp"), "layout_size_contained_grid_lanes(") &&
              has(read("tests/ui/grid_wpt_lane_nested.hpp"), "grid_lane_containing_block(") &&
              has(read("tests/ui/grid_wpt_lane_list.hpp"), "ScrollableListElement list(") &&
              has(read("tests/ui/grid_wpt_lane_list.hpp"), "layout_size_contained_grid_lanes(") &&
              !has(read("tests/ui/grid_wpt_boxes.hpp"), "lane_list_bounds("),
          "list viewport probes require a native control and native size containment");
}

} // namespace framework_checks
