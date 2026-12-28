#pragma once
#include "../framework_fixes_checks.hpp"
#include "fragment_absolute_checks.hpp"

namespace framework_checks {
inline void check_grid_fragment_viewport() {
  check_grid_fragment_absolute();
  check_limits({
    {"tests/architecture/grid/fragment_viewport_checks.hpp", 45},
    {"src/ui/element_grid_fragment_viewport_internal.hpp", 25},
    {"src/ui/element_grid_fragment_viewport.cpp", 100},
    {"src/ui/element_grid_fragment_clip.cpp", 75},
    {"tests/ui/grid_fragment_clip_test.cpp", 110},
    {"tests/ui/grid_clip_break_wpt_test.cpp", 145},
    {"tests/ui/grid_fragment_clip_edges_test.cpp", 100},
  });
  const auto suite = read("tests/ui/mcpp.toml");
  const auto viewport = read("src/ui/element_grid_fragment_viewport.cpp");
  const auto clip = read("src/ui/element_grid_fragment_clip.cpp");
  const auto replay = read("tests/ui/grid_clip_break_wpt_test.cpp");
  require(has(viewport, "overflow_axes(") && has(viewport, "viewport.clip(") &&
              has(viewport, "paginate_tracks(") && !has(viewport, "layout_grid(") &&
              has(clip, "FragmentViewport::clip(") && has(clip, "flow.background_fills") &&
              has(read("src/ui/element_grid_fragment_items.cpp"), "needs_fragment_viewport(") &&
              has(suite, "grid_fragment_clip_test.cpp") && has(suite, "grid_fragment_clip_edges_test.cpp"),
          "Grid overflow must limit only this subtree's page destinations, item clips and fill indices");
  require(has(suite, "grid_clip_break_wpt_test.cpp") && has(replay, "layout_grid_fragment_flow(") &&
              has(replay, "item.paint(ink)") && has(replay, "grid_wpt::clipped_fill("),
          "Verify clipped overflow with actual Grid flow and native paint");
}
} // namespace framework_checks
