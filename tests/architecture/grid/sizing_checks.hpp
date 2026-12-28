#pragma once
#include "../framework_fixes_checks.hpp"
#include "ratio_fit_checks.hpp"
namespace framework_checks {

inline void check_grid_sizing() {
  check_grid_ratio_fit();
  check_limits({
    {"tests/architecture/grid/sizing_checks.hpp", 48},
    {"src/ui/element_grid_item_fit.cpp", 60},
    {"tests/ui/grid_item_fit_test.cpp", 130},
    {"tests/ui/grid_logical_feedback_test.cpp", 130},
    {"tests/ui/grid_fraction_range_test.cpp", 105}, {"tests/ui/grid_fraction_gutter_test.cpp", 75},
    {"src/ui/element_grid_baseline_space.cpp", 70},
    {"tests/ui/grid_baseline_space_test.cpp", 100},
  });
  require(has(read("src/ui/element_grid_constraints.cpp"), "fit_auto_inline(") &&
              has(read("src/ui/element_grid_item_fit.cpp"), "Layout::block_width(") &&
              has(read("src/ui/element_grid_item_fit.cpp"), "parent->item_inline_space") &&
              has(read("src/ui/element_grid_dimensions.cpp"), "spec_.item_inline_space") &&
              has(read("src/ui/element_grid_probe_cache.cpp"), "item_inline_space") &&
              has(read("tests/ui/mcpp.toml"), "grid_item_fit_test.cpp") &&
              has(read("tests/ui/mcpp.toml"), "grid_fraction_gutter_test.cpp") &&
              has(read("tests/ui/mcpp.toml"), "grid_fraction_range_test.cpp"),
          "Grid item fits keep available space separate from limits and share intrinsic sizing");
  require(has(read("src/ui/element_grid_baseline_space.cpp"), "Layout::resolve_baseline_space(") &&
              has(read("src/ui/element_grid_baselines.cpp"), "resolve_baseline_space(c, width)") &&
              has(read("src/ui/element_grid_subgrid_edges.cpp"), "c.baseline_inset") &&
              has(read("tests/ui/mcpp.toml"), "grid_baseline_space_test.cpp"),
          "Percentage baseline synthesis must use the final shared track extent");
  require(has(read("tests/ui/mcpp.toml"), "grid_logical_feedback_test.cpp") &&
              has(read("src/ui/element_grid_orthogonal.cpp"), "measure(first_width, true)") &&
              has(read("src/ui/element_grid_feedback.cpp"), "flex_detail::axes(flow)") &&
              has(read("src/ui/element_grid_layout.cpp"), "relays_height(") &&
              has(read("src/ui/element_grid_orthogonal.cpp"), "relays_height(") &&
              has(read("src/ui/element_grid_subgrid.cpp"), "heights.area(") &&
              has(read("src/ui/element_grid_subgrid.cpp"), "nested.probes_.measure(") &&
              has(read("src/ui/element_grid_probe_cache.cpp"), "relays_height("),
          "nested and wrapping height dependencies must share the feedback policy");
  require(has(read("src/ui/element_grid_block_intrinsic.cpp"), "Layout::block_width(") &&
              has(read("src/ui/element_grid_lane_tracks.cpp"), "Layout::block_width(") &&
              has(read("src/ui/element_grid_layout.cpp"), "block_width(") &&
              has(read("src/ui/element_grid_content_sizes.cpp"), "block_width(") &&
              has(read("src/ui/element_grid_subgrid.cpp"), "block_width("),
          "Grid and shared axes must use the same block contribution algorithm");
}
} // namespace framework_checks
