#pragma once
#include "../framework_fixes_checks.hpp"
#include "stacking_checks.hpp"
namespace framework_checks {

inline void check_grid_position() {
  check_grid_stacking();
  check_limits({
    {"src/ui/element_grid_absolute.cpp", 100},
    {"src/ui/element_grid_absolute_size_internal.hpp", 18},
    {"src/ui/element_grid_absolute_size.cpp", 80},
    {"src/ui/element_grid_host_layers.cpp", 90},
    {"src/ui/element_grid_position_alignment.cpp", 70},
    {"src/ui/element_grid_position_edges.cpp", 40},
    {"src/ui/element_grid_position_offsets.cpp", 90},
    {"src/ui/element_grid_positioned.cpp", 50},
    {"src/ui/element_grid_relative_item.cpp", 100},
    {"src/ui/element_grid_static_area.cpp", 65},
    {"src/ui/element_grid_static_fit.cpp", 55},
    {"tests/ui/grid_position_fallback_test.cpp", 90},
    {"tests/ui/grid_static_baseline_test.cpp", 95},
    {"tests/ui/grid_position_overflow_test.cpp", 100},
    {"tests/ui/grid_position_scroll_area_test.cpp", 100}, {"tests/ui/grid_position_collapsed_test.cpp", 100},
    {"tests/ui/grid_position_flow_extent_test.cpp", 100},
    {"tests/ui/grid_position_size_test.cpp", 110},
  });
  require(has(read("src/ui/element_grid_absolute.cpp"), "fit_positioned_item(") &&
              has(read("src/ui/element_grid_absolute_size.cpp"), "layout.fit_css_item(") &&
              has(read("src/ui/element_grid_absolute_size.cpp"), "input.parent_tracks") &&
              !has(read("src/ui/element_grid_absolute.cpp"), "fit_css_item(") &&
              !has(read("src/ui/element_grid_absolute_size_internal.hpp"), "stretches("),
          "positioned sizing must reuse the intrinsic Grid pass without inheriting tracks");
  require(has(read("src/ui/element_grid_overflow.cpp"), "Layout::scroll_size(bool in_flow_only)") &&
              has(read("src/ui/element_grid_alignment.cpp"), "include_flow_box(*in_flow_extent_") &&
              has(read("src/ui/element_grid_absolute.cpp"), "scroll_size(true)") &&
              has(read("src/ui/element_grid_position_edges.cpp"), "float scroll_extent") &&
              has(read("tests/ui/mcpp.toml"), "grid_position_collapsed_test.cpp"),
          "Grid auto edges must use the native in-flow overflow measurement, not positioned siblings");
  require(has(read("src/ui/element_grid_position_alignment.cpp"), "GridAlign positioned_fallback(") &&
              has(read("src/ui/element_grid_absolute.cpp"), "positioned_fallback(") &&
              has(read("src/ui/element_grid_lane_absolute.cpp"), "positioned_fallback("),
          "abspos Grid and lanes share self-relative baseline fallbacks");
  require(has(read("src/ui/element_grid_static_area.cpp"), "GridElement::grid_static_position(") &&
              has(read("src/ui/element_grid_static_area.cpp"), "positioned_fallback(value)") &&
              has(read("tests/ui/mcpp.toml"), "grid_static_baseline_test.cpp") &&
              has(read("src/ui/element_grid_static_fit.cpp"), "void fit_static_grid(") &&
              has(read("src/ui/element_grid_absolute.cpp"), "fit_static_grid(") &&
              has(read("src/ui/element_grid_lane_absolute.cpp"), "fit_static_grid(") &&
              has(read("src/ui/element_grid_absolute.cpp"), "static_grid_origin(") &&
              !has(read("include/cgpui/ui/element_grid.hpp"), "stack_box_content_rect("),
          "static nested Grid positioning belongs to native layout");
  require(has(read("src/ui/element_grid_host_layers.cpp"), "grid_static_position(") &&
              has(read("src/ui/element_layer_ordering.cpp"), "HostLayers::active(") &&
              has(read("src/ui/element_style_nodes.cpp"), "Traversal::hit") &&
              has(read("src/ui/element_style_paint.cpp"), "Traversal::paint"),
          "positioning hosts export stacking order to both paint and hit testing");
}

} // namespace framework_checks
