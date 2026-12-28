#pragma once
#include "../framework_fixes_checks.hpp"
#include "fragment_opportunity_checks.hpp"
namespace framework_checks {
inline void check_grid_fragment_tracks() {
  check_grid_fragment_opportunities();
  check_limits({
    {"tests/architecture/grid/fragment_track_checks.hpp", 30},
    {"src/ui/element_grid_fragment_tracks_internal.hpp", 30},
    {"src/ui/element_grid_fragment_tracks.cpp", 80},
    {"tests/ui/grid_fragment_tracks_test.cpp", 115},
    {"src/ui/element_grid_fragment_projection_internal.hpp", 20},
    {"src/ui/element_grid_fragment_sources.cpp", 60},
    {"tests/ui/grid_fragment_resume_test.cpp", 90},
  });
  const auto sources = read("src/ui/element_grid_fragment_sources.cpp");
  require(has(sources, "collect_fragment_items(") && !has(sources, "range.span != 1") &&
              has(read("src/ui/element_grid_fragment_projection.cpp"), "projected.earliest") &&
              has(read("tests/ui/mcpp.toml"), "grid_fragment_resume_test.cpp"),
          "Nested continuations must keep per-track destinations, including for spanning items");
  const auto track = read("src/ui/element_grid_fragment_tracks.cpp");
  require(has(track, "FragmentTrackPlan::start(") && !has(track, "layout_grid(") &&
              has(read("src/ui/element_grid_fragment_flow.cpp"), "FragmentTrackPlan plan") &&
              has(read("src/ui/element_grid_snapshot.cpp"), "flow_->growable") &&
              has(read("tests/ui/mcpp.toml"), "grid_fragment_tracks_test.cpp"),
          "Pagination must place resolved tracks without repeating CSS track sizing");
}

} // namespace framework_checks
