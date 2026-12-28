#pragma once
#include "../framework_fixes_checks.hpp"

namespace framework_checks {
inline void check_grid_fragment_decoration() {
  check_limits({
    {"tests/architecture/grid/fragment_decoration_checks.hpp", 42},
    {"src/ui/element_grid_fragment_background.cpp", 50},
    {"src/ui/element_grid_fragment_decoration.cpp", 65},
    {"tests/ui/grid_fragment_decoration_test.cpp", 105},
    {"tests/ui/grid_rigid_break_wpt_test.cpp", 145},
    {"tests/ui/grid_nested_break_wpt_test.cpp", 145},
  });
  const auto suite = read("tests/ui/mcpp.toml");
  const auto block = read("src/ui/element_grid_fragment_decoration.cpp");
  const auto background = read("src/ui/element_grid_fragment_background.cpp");
  const auto paint = read("src/ui/element_grid_fragment_paint.cpp");
  const auto nested = read("tests/ui/grid_nested_break_wpt_test.cpp");
  const auto rigid = read("tests/ui/grid_rigid_break_wpt_test.cpp");
  require(has(block, "slice_stack(") && has(block, "viewport.clip(") && has(block, "decoration_box") &&
              has(paint, "paint_layers(") && !has(block, "place_layout(") &&
              has(suite, "grid_fragment_decoration_test.cpp"),
          "Separate the fragmented box decoration from its descendants' overflow and clip");
  require(has(read("include/cgpui/ui/grid_fragment_paint.hpp"), "paint_grid_fragment_background(") &&
              has(background, "paint_styled_box_base(") && !has(background, ".paint(") &&
              !has(background, "place_layout(") && has(nested, "paint_grid_fragment_background(") &&
              !has(nested, "place_layout(") && has(suite, "grid_nested_break_wpt_test.cpp"),
          "A joined Grid background must neither move the source nor replay its child tree");
  require(has(suite, "grid_rigid_break_wpt_test.cpp") && has(rigid, "layout_grid_fragment_flow(") &&
              has(rigid, "paint_grid_fragment_slice(") && has(rigid, "flow.background_fills") &&
              has(rigid, "grid_wpt::clipped_fill(") && has(nested, "grid_wpt::clipped_fill("),
          "Compare the real clipped paint and independent solid fills of fragmented Grid items");
}
} // namespace framework_checks
