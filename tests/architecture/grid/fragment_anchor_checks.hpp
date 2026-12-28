#pragma once
#include "../framework_fixes_checks.hpp"

namespace framework_checks {
inline void check_grid_fragment_anchors() {
  check_limits({
    {"tests/architecture/grid/fragment_anchor_checks.hpp", 32},
    {"src/ui/element_grid_fragment_walk_internal.hpp", 45},
    {"src/ui/element_grid_fragment_anchor_internal.hpp", 25},
    {"src/ui/element_grid_fragment_static_internal.hpp", 25},
    {"src/ui/element_grid_fragment_static.cpp", 75},
    {"tests/ui/grid_fragment_static_test.cpp", 95},
    {"tests/ui/grid_fragment_export_path_test.cpp", 80},
    {"tests/ui/grid_fragment_positioned_size_test.cpp", 90},
  });
  const auto suite = read("tests/ui/mcpp.toml");
  const auto size = read("src/ui/element_grid_absolute_size.cpp");
  require(has(read("src/ui/element_grid_fragment_static.cpp"), "static_block_style(") &&
              has(read("src/ui/element_grid_fragment_anchor.cpp"), "source.inset_alignment(") &&
              has(suite, "grid_fragment_static_test.cpp"),
          "Use the block's static rectangle and inherited direction across fragment boundaries");
  require(has(read("src/ui/element_grid_fragment_anchor.cpp"), "empty_positioned_size(") &&
              has(size, "constrain_css_item(") && has(suite, "grid_fragment_positioned_size_test.cpp"),
          "Re-evaluate positioned sizes with the shared CSS item constraints");
  require(has(read("src/ui/element_grid_fragment_absolute.cpp"), "anchor.descendants") &&
              has(read("src/ui/element_grid_fragment_anchor_internal.hpp"), "struct FragmentAnchor") &&
              has(suite, "grid_fragment_export_path_test.cpp"),
          "An anchor must keep its entire source path until slicing");
}
} // namespace framework_checks
