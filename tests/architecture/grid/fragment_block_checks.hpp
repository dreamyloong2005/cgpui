#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {
inline void check_grid_fragment_blocks() {
  check_limits({
    {"tests/architecture/grid/fragment_block_checks.hpp", 45},
    {"include/cgpui/ui/grid_fragment_fill.hpp", 20},
    {"src/ui/element_grid_block_breaks_internal.hpp", 20},
    {"src/ui/element_grid_block_breaks.cpp", 55},
    {"src/ui/element_grid_fragment_blocks.cpp", 85},
    {"src/ui/element_grid_fragment_capture.cpp", 40},
    {"src/ui/element_grid_fragment_fill_internal.hpp", 30},
    {"src/ui/element_grid_fragment_fill.cpp", 80},
    {"src/ui/element_grid_fragment_slack.cpp", 45},
    {"tests/ui/grid_fragment_block_edges_test.cpp", 90},
    {"tests/ui/grid_fragment_blocks_test.cpp", 110},
    {"tests/ui/grid_fragment_slack_test.cpp", 65},
    {"tests/ui/grid_fragment_wpt_test.cpp", 105},
  });
  const auto suite = read("tests/ui/mcpp.toml");
  const auto blocks = read("src/ui/element_grid_fragment_blocks.cpp");
  const auto fills = read("src/ui/element_grid_fragment_fill.cpp");
  const auto api = read("include/cgpui/ui/grid_fragment_flow.hpp");
  require(has(read("src/ui/element_grid_break_capture.cpp"), "block_edges(") &&
              has(read("src/ui/element_grid_block_breaks.cpp"), "Position::relative") &&
              has(read("src/ui/element_grid_fragment_capture.cpp"), "capture_block_flow(") &&
              has(blocks, "layout.break_points(") && !has(blocks, "layout_grid(") &&
              has(suite, "grid_fragment_block_edges_test.cpp") && has(suite, "grid_fragment_blocks_test.cpp"),
          "Block edges and internal class A boundaries must use the final native block stack");
  require(has(read("include/cgpui/ui/grid_fragment_fill.hpp"), "struct GridFragmentFill") &&
              has(api, "background_fills") && !has(api, "struct GridFragmentFill") &&
              has(read("src/ui/element_grid_fragment_position.cpp"), "fills.finish(") &&
              has(read("src/ui/element_grid_fragment_slack.cpp"), "FragmentProjection content") &&
              has(fills, "FragmentFills::finish(") && !has(fills, "place_layout(") &&
              has(read("tests/ui/grid_fragment_wpt_test.cpp"), "layout_grid_fragment_flow(") &&
              has(suite, "grid_fragment_slack_test.cpp") && has(suite, "grid_fragment_wpt_test.cpp"),
          "A solid background continuation must not resize or replay child content");
}
} // namespace framework_checks
