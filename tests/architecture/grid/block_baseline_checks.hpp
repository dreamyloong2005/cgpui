#pragma once
#include "../framework_fixes_checks.hpp"
#include "inline_baseline_checks.hpp"
namespace framework_checks {
inline void check_grid_block_baselines() {
  check_grid_inline_baseline();
  check_limits({
    {"tests/architecture/grid/block_baseline_checks.hpp", 30},
    {"tests/ui/grid_block_baseline_test.cpp", 105},
    {"src/ui/element_grid_subgrid_export_internal.hpp", 25},
    {"src/ui/element_grid_subgrid_export.cpp", 80},
    {"tests/ui/grid_subgrid_export_test.cpp", 100},
  });
  const auto shared = read("src/ui/element_grid_subgrid_export.cpp");
  require(has(shared, "Layout::export_groups(") && has(shared, "context.shifts_") &&
              has(read("src/ui/element_grid_alignment.cpp"), "layout_bound_item(") &&
              has(read("src/ui/element_grid_export_baseline.cpp"), "item.shared->edge") &&
              has(read("tests/ui/mcpp.toml"), "grid_subgrid_export_test.cpp"),
          "Only final shared-axis groups may override the parent's grid-order baseline");
  const auto metrics = read("src/ui/element_grid_container_baselines.cpp");
  require(has(metrics, "Layout::item_baseline(") &&
              has(metrics, "flex->block_baseline(last)") &&
              has(metrics, "item_baseline(unwrap(child.get())") &&
              has(read("src/ui/element_grid_descendant_image.cpp"), "input.constraints.min_size = {};") &&
              has(read("tests/ui/mcpp.toml"), "grid_block_baseline_test.cpp"),
          "Grid reads natural block and Flex baselines without stretching each descendant");
}

} // namespace framework_checks
