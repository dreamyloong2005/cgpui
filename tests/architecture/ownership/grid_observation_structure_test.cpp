#include "inspector_structure.hpp"
#include "../support/architecture_test_discovery_test_support.hpp"

using inspector_guard::check;

int main() try {
  const auto passive = {"layout_grid(", ".layout(", "->layout(", "place_layout(", "dispatch_", "set_element_tree(",
                        "const_cast", "thread_local", "request_capture("};
  check("include/cgpui/ui/observation/grid.hpp", 45,
        {"struct GridTrackSample", "struct GridAxisSample", "struct GridSample", "separation_after", "names"},
        {"Element", "GridLayout", "GridTemplate", "std::span", "string_view", "src/", "shared_ptr", "void*"});
  check("include/cgpui/ui/observation/frame.hpp", 60, {"std::vector<GridSample> grids", "grid_samples_incomplete"});
  check("include/cgpui/ui/observation/observer.hpp", 90, {"max_grid_tracks = 0"});
  check("include/cgpui/ui/layout.hpp", 85, {"LayoutObserver* grid_observer = nullptr"},
        {"FrameObserver", "GridSample", "observation/", "thread_local"});
  check("src/ui/element_grid_observer_internal.hpp", 35,
        {"struct AxisView", "struct LayoutObserver", "const Axis&", "class PlacementScope"},
        {"GridSample", "FrameSample", "FrameObserver", "std::vector", "thread_local"});
  const auto layout = check("src/ui/element_grid_layout.cpp", 150,
        {"layout.run(input.grid_observer)", "if (input.grid_observer || input.flex_observer) placement.emplace(*this, input)",
         "run_lane_element(false)", "observer->record("},
        {"GridTrace", "GridSample", "FrameObserver", "layout_grid(", "thread_local"});
  if (layout.find("placement.emplace(") > layout.find("layout.run(input.grid_observer)"))
    throw std::runtime_error("Grid replacement must release quota before measuring descendants");
  check("src/ui/element_placement_observer.cpp", 45, {"namespace cgpui::grid_detail", "sink_->grid(owner_)",
        "sink_->leave(owner_)"}, passive);
  check("src/ui/observation/placement_trace.cpp", 75, {"PlacementTrace::grid(", "replace(owner, true)",
        "grids_->discard(", "order_.lower_bound("}, passive);
  for (auto path : {"src/ui/runtime_renderer_frame_results.cpp", "src/ui/runtime_window_frame_results.cpp"})
    check(path, 160, {"sample ? sample->grid_observer : nullptr"}, {"GridTrace", "GridElement", "GridSample"});
  check("src/ui/observation/grid_trace_internal.hpp", 50, {"class GridTrace", "pending_"}, passive);
  const auto trace = check("src/ui/observation/grid_trace.cpp", 135,
        {"GridTrace::record(", "GridTrace::bind(", "GridTrace::finish(", "tracks_left_", "bytes_left_",
         "frame.nodes[node].bounds", "grid_samples_incomplete"}, passive);
  if (trace.contains("placements->grid(")) throw std::runtime_error("late Grid replacement");
  check("src/ui/observation/dynamic_tree.cpp", 55, {"grids_->bind("}, passive);
  check("src/ui/observation/observer.cpp", 275, {"if (state.limits_.max_grid_tracks)"}, {"layout_grid("});
  check("examples/inspector/session.cpp", 100, {"if (grid_mode)", "max_grid_tracks", "exclude_window("});
  check("examples/inspector/grid_scene.cpp", 75, {"GridScene::render(", "subgrid_columns", "column_names"}, passive);
  check("examples/inspector/panel_grid.cpp", 110, {"preview_.outline(", "separation_after", "axis.inherited"}, passive);
  check("examples/inspector/panel_selection.cpp", 110, {"bounds_candidates(", "frame_->grids"}, passive);
  check("examples/inspector/main.cpp", 70, {"--grid", "--grid-smoke"});
  check("examples/inspector/mcpp.toml", 40, {"panel_grid.cpp", "panel_selection.cpp", "grid_scene.cpp", "grid_smoke.cpp"});
  check("examples/inspector/grid_smoke.cpp", 100, {"LayoutSmoke::grid(", "geometry(frame, rtl)",
        "matches(point, color", "controls(frame.grids[0].node", "nested.columns.inherited"}, passive);
  check("examples/inspector/layout_smoke.cpp", 110, {"probe.grid(second)", "ticket.frame()", "ticket.pixels()", "pixel_rgba8(",
        "fallback_reason", "last_event_dispatch", "physical=unverified"}, passive);
  check("scripts/ci/check_preview_experiments.py", 75, {"EDITOR + GRID", "Select a grid to inspect tracks."});
  check("tests/ci/preview_experiments_fixture_test.py", 90, {"test_grid_is_local_to_inspector("});
  check("include/cgpui/devtools/inspection.hpp", 75, {"struct InspectionSnapshot"}, {"GridSample", "GridAxisSample"});
  check("src/devtools/inspect/inspection.cpp", 110, {"InspectionSession::read("}, {"->grids", "grid_samples"});
  check("tests/ui/mcpp.toml", 220, {"frame_observation_grid_test.cpp", "frame_observation_grid_axes_test.cpp",
                                   "frame_observation_grid_limits_test.cpp"});
  check("tests/devtools/mcpp.toml", 60, {"panel_grid_test.cpp"});
  const std::string probe = "tests/header_cleanliness/grid_observation_header_cleanliness.cpp";
  if (!cgpui_test::architecture_registered_sources(CGPUI_SOURCE_ROOT).contains(probe))
    throw std::runtime_error("missing registration: " + probe);
  check(probe, 12, {"#include \"cgpui/ui/observation/grid.hpp\"", "cgpui::GridSample"});
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
