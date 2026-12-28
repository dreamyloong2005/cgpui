#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_grid_lane_hosts() {
  check_limits({
    {"tests/ui/grid_wpt_lane_baseline_axis.hpp", 35},
    {"tests/ui/grid_wpt_lane_baseline_hidden.hpp", 95},
    {"tests/ui/grid_wpt_lane_baseline_panel.hpp", 105},
    {"tests/ui/grid_wpt_lane_baseline_query.hpp", 90},
    {"tests/ui/grid_wpt_lane_baseline_reference.hpp", 110},
    {"tests/ui/grid_wpt_lane_baseline_tile.hpp", 130},
    {"tests/ui/grid_wpt_lane_baseline_tree.hpp", 40},
    {"tests/ui/grid_wpt_lane_baselines.hpp", 110},
    {"tests/ui/grid_wpt_lane_bitmap.hpp", 90},
    {"tests/ui/grid_wpt_lane_canvas.hpp", 75},
    {"tests/ui/grid_wpt_lane_containment.hpp", 95},
    {"tests/ui/grid_wpt_lane_control_line.hpp", 85},
    {"tests/ui/grid_wpt_lane_crashes.hpp", 145},
    {"tests/ui/grid_wpt_lane_edit.hpp", 90},
    {"tests/ui/grid_wpt_lane_feedback.hpp", 85},
    {"tests/ui/grid_wpt_lane_fixed.hpp", 55},
    {"tests/ui/grid_wpt_lane_flex.hpp", 85},
    {"tests/ui/grid_wpt_lane_flow.hpp", 120},
    {"tests/ui/grid_wpt_lane_gap.hpp", 45},
    {"tests/ui/grid_wpt_lane_hosts.hpp", 50},
    {"tests/ui/grid_wpt_lane_images.hpp", 50},
    {"tests/ui/grid_wpt_lane_intrinsic.hpp", 120},
    {"tests/ui/grid_wpt_lane_items.hpp", 120},
    {"tests/ui/grid_wpt_lane_line.hpp", 145},
    {"tests/ui/grid_wpt_lane_list.hpp", 85},
    {"tests/ui/grid_wpt_lane_minmax_image.hpp", 50},
    {"tests/ui/grid_wpt_lane_nested.hpp", 120},
    {"tests/ui/grid_wpt_lane_nested_scroll.hpp", 60},
    {"tests/ui/grid_wpt_lane_overflow.hpp", 75},
    {"tests/ui/grid_wpt_lane_page_scroll.hpp", 45},
    {"tests/ui/grid_wpt_lane_placement.hpp", 75},
    {"tests/ui/grid_wpt_lane_position.hpp", 100},
    {"tests/ui/grid_wpt_lane_position_host.hpp", 85},
    {"tests/ui/grid_wpt_lane_repeat.hpp", 80},
    {"tests/ui/grid_wpt_lane_scroll.hpp", 120},
    {"tests/ui/grid_wpt_lane_scroll_tree.hpp", 110},
    {"tests/ui/grid_wpt_lane_scrollport.hpp", 110},
    {"tests/ui/grid_wpt_lane_subgrid.hpp", 55},
    {"tests/ui/grid_wpt_lane_text.hpp", 70},
    {"tests/ui/grid_wpt_lane_track_host.hpp", 75},
    {"tests/ui/grid_wpt_lane_units.hpp", 50},
    {"tests/ui/grid_wpt_lane_vertical.hpp", 55},
    {"tests/ui/grid_wpt_lane_viewport.hpp", 115},
    {"tests/ui/grid_wpt_lane_writing.hpp", 85},
    {"tests/ui/grid_wpt_lanes.hpp", 50},
    {"tests/ui/grid_wpt_lanes_harness.hpp", 105},
    {"tests/ui/grid_wpt_lanes_measurement.hpp", 80},
    {"tests/ui/grid_wpt_lanes_paint.hpp", 150},
  });
  require(has(read("tests/ui/grid_wpt_lane_baseline_panel.hpp"), "baseline_subject(") &&
              has(read("tests/ui/grid_wpt_lane_baseline_tree.hpp"), "std::make_unique<LaneHiddenLine>") &&
              has(read("tests/ui/grid_wpt_lane_baseline_hidden.hpp"), "measure_paint_label(") &&
              has(read("tests/ui/grid_wpt_lane_baseline_reference.hpp"), "axes.physical("),
          "isolate baseline panel coordinates, glyph metrics and nested tree construction");
  require(has(read("src/ui/element_grid_lane_container_baseline.cpp"), "grid_lane_stacking_baselines(") &&
              has(read("src/ui/element_grid_lanes_placement.cpp"), "first_in_track = true") &&
              has(read("tests/ui/grid_wpt_lane_baseline_tile.hpp"), "grid_lane_stacking_baselines(") &&
              has(read("tests/ui/grid_wpt_lane_baseline_query.hpp"), "place_grid_lane_item(") &&
              !has(read("tests/ui/grid_wpt_lane_baseline_reference.hpp"), "layout_grid_lanes("),
          "lane baseline export must use placement edges and an independent reference");
}

} // namespace framework_checks
