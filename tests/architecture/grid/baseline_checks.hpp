#pragma once
#include "../framework_fixes_checks.hpp"
#include "block_baseline_checks.hpp"
#include "baseline_group_checks.hpp"
namespace framework_checks {
inline void check_grid_baselines() {
  check_grid_block_baselines();
  check_grid_baseline_groups();
  check_limits({
    {"tests/architecture/grid/baseline_checks.hpp", 35},
    {"src/ui/element_grid_export_baseline.cpp", 75},
    {"tests/ui/grid_baseline_flow_test.cpp", 110},
    {"tests/ui/grid_wpt_overflow_baseline_test.cpp", 50},
  });
  const auto reference = read("tests/ui/grid_wpt_overflow_flex.hpp");
  require(has(reference, "FlexElement flex(") && has(reference, "flex.block_baseline(false)") &&
              !has(reference, "GridElement") &&
              has(read("tests/ui/mcpp.toml"), "grid_wpt_overflow_baseline_test.cpp"),
          "Overflow comparisons require an independent native Flexbox reference");
  const auto exports = read("src/ui/element_grid_export_baseline.cpp");
  const auto metrics = read("src/ui/element_grid_container_baselines.cpp");
  const auto place = read("src/ui/element_grid_alignment.cpp");
  require(has(exports, "Layout::container_baseline(") &&
              has(exports, "GridBaselineFallback::prefer_natural") &&
              has(read("src/ui/element_grid_template.cpp"), "GridBaselineFallback::grid_order") &&
              has(exports, "item.flow_block_origin") && !has(exports, "bounds->origin") &&
              has(place, "item.flow_block_origin =") &&
              place.find("item.flow_block_origin =") < place.find("grid_relative_offset(") &&
              has(read("src/ui/element_grid_lane_element.cpp"), "item.flow_block_origin =") &&
              has(metrics, "float scroll_baseline(") && has(exports, "scroll_baseline(root_") &&
              has(read("tests/ui/mcpp.toml"), "grid_baseline_flow_test.cpp"),
          "Grid exports in-flow baselines, with scroll limits shared by containers and items");
}
} // namespace framework_checks
