#pragma once
#include "../framework_fixes_checks.hpp"
#include "fragment_anchor_checks.hpp"
namespace framework_checks {
inline void check_grid_fragment_descendants() {
  check_grid_fragment_anchors();
  check_limits({
    {"tests/architecture/grid/fragment_descendant_checks.hpp", 40},
    {"include/cgpui/ui/grid_fragment_paint.hpp", 25},
    {"src/ui/element_grid_fragment_paint.cpp", 55},
    {"src/ui/element_grid_layer_queries.cpp", 45},
    {"src/ui/element_grid_fragment_exports.cpp", 60},
    {"src/ui/element_grid_fragment_positioned_fill.cpp", 40},
    {"tests/ui/grid_fragment_descendant_test.cpp", 90},
    {"tests/ui/grid_descendant_break_panels.hpp", 75},
    {"tests/ui/grid_descendant_break_wpt_test.cpp", 145},
  });
  const auto suite = read("tests/ui/mcpp.toml");
  const auto paint = read("src/ui/element_grid_fragment_paint.cpp");
  const auto capture = read("src/ui/element_grid_fragment_exports.cpp");
  const auto replay = read("tests/ui/grid_descendant_break_wpt_test.cpp");
  const auto layers = read("src/ui/element_grid_host_layers_internal.hpp");
  const auto walk = read("src/ui/element_grid_fragment_walk_internal.hpp");
  require(has(layers, "std::span<const Detached> detached") && !has(layers, "<vector>") &&
              has(read("src/ui/element_grid_layer_index_internal.hpp"), "struct HostLayers::Layers"),
          "The fragment paint filter borrows its inputs; keep layer storage in the private index");
  require(has(capture, "visit_fragment_exports(") && has(walk, "establishes_block_cb(") &&
              has(walk, "positionable_block(") && has(suite, "grid_fragment_export_path_test.cpp") &&
              has(paint, "visit_fragment_exports(") && has(paint, "HostLayers") && !has(paint, "place_layout(") &&
              has(read("src/ui/element_grid_layer_queries.cpp"), "HostLayers::promoted(") &&
              has(read("include/cgpui/ui/grid_fragment_paint.hpp"), "paint_grid_fragment_slice(") &&
              has(suite, "grid_fragment_descendant_test.cpp"),
          "One shared export rule must prevent duplicate paint without mutation of the retained tree");
  require(has(suite, "grid_descendant_break_wpt_test.cpp") && has(replay, "paint_grid_fragment_slice(") &&
              has(replay, "flow.background_fills") && has(replay, "grid_wpt::clipped_fill("),
          "Fragmented descendants must replay through the native slice paint API");
}
} // namespace framework_checks
