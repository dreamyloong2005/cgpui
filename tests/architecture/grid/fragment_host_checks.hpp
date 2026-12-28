#pragma once
#include "../framework_fixes_checks.hpp"

namespace framework_checks {
inline void check_grid_fragment_host() {
  check_limits({
    {"tests/architecture/grid/fragment_host_checks.hpp", 40},
    {"include/cgpui/ui/grid_fragment_context.hpp", 30},
    {"src/ui/element_grid_fragment_host.cpp", 35},
    {"src/ui/element_grid_fragment_host_internal.hpp", 25},
    {"src/ui/element_grid_fragment_root.cpp", 45},
    {"tests/ui/grid_fragment_root_edges_test.cpp", 95},
    {"src/ui/element_grid_fragment_margin.cpp", 50},
    {"tests/ui/grid_fragment_host_test.cpp", 105},
    {"tests/ui/grid_host_break_wpt_test.cpp", 130},
    {"tests/ui/grid_margin_break_wpt_test.cpp", 125},
  });
  const auto suite = read("tests/ui/mcpp.toml");
  const auto host = read("src/ui/element_grid_fragment_host.cpp");
  const auto margin = read("src/ui/element_grid_fragment_margin.cpp");
  const auto clipped = read("tests/ui/grid_host_break_wpt_test.cpp");
  const auto signed_edge = read("tests/ui/grid_margin_break_wpt_test.cpp");
  const auto root = read("src/ui/element_grid_fragment_root.cpp");
  require(has(root, "border_bounds(") && has(root, "flow.decoration_end") &&
              has(suite, "grid_fragment_root_edges_test.cpp"),
          "Charge leading and trailing Grid edges once before limiting the destination");
  require(has(read("include/cgpui/ui/grid_fragment_context.hpp"), "clip_extent") &&
              has(host, "clip(axis, flow)") && has(host, "flow.overflow_extent") &&
              !has(host, "flow.content_extent") && has(suite, "grid_fragment_host_test.cpp") &&
              has(suite, "grid_host_break_wpt_test.cpp") && has(clipped, "ctx.clip_extent") &&
              has(clipped, "paint_grid_fragment_slice(") && has(clipped, "grid_wpt::clipped_fill("),
          "The clip inherited from a host must not resize the continuous Grid");
  require(has(read("src/ui/element_grid_fragment_position.cpp"), "include_start_margin(") &&
              has(margin, "border_bounds(") && has(margin, "overflow_axes(") && !has(margin, "place_layout(") &&
              has(suite, "grid_margin_break_wpt_test.cpp") && has(signed_edge, "paint_grid_fragment_slice(") &&
              has(signed_edge, "grid_wpt::clipped_fill("),
          "Project negative leading margins in source paint, not earlier fragmentainers");
}
} // namespace framework_checks
