#include "inspector_structure.hpp"
#include "../support/architecture_test_discovery_test_support.hpp"

using inspector_guard::check;

int main() try {
  const auto passive = {"layout_css(", ".layout(", "->layout(", "place_layout(", "dispatch_",
                        "const_cast", "thread_local", "request_capture(", "set_element_tree("};
  check("include/cgpui/ui/observation/flex.hpp", 45,
        {"struct FlexSample", "struct FlexLineSample", "struct FlexItemSample", "free_space", "auto_margin"},
        {"Element", "FlexStyle", "LayoutInput", "std::span", "src/", "shared_ptr", "void*"});
  check("include/cgpui/ui/observation/frame.hpp", 60, {"std::vector<FlexSample> flexes", "flex_samples_incomplete"});
  check("include/cgpui/ui/observation/observer.hpp", 90, {"max_flex_items = 0"});
  check("include/cgpui/ui/layout.hpp", 85, {"LayoutObserver* flex_observer = nullptr"},
        {"FrameObserver", "FlexSample", "observation/", "thread_local"});
  check("src/ui/element_flex_observer_internal.hpp", 30, {"struct LayoutObserver", "virtual bool begin(",
        "virtual void line(", "virtual void item("}, {"FlexSample", "FrameSample", "std::vector", "thread_local"});
  check("src/ui/element_flex_place.cpp", 115, {"ctx.input.flex_observer", "observer->begin(", "observer->line(",
        "observer->item(", "ctx.gap + dist.between"}, {"FlexTrace", "FlexSample", "FrameObserver", "thread_local"});
  check("src/ui/element_flex_css.cpp", 140, {"if (input.grid_observer || input.flex_observer)",
        "placement->restore(ctx.input)"}, {"FlexSample", "FrameObserver"});
  check("src/ui/element_placement_observer_internal.hpp", 45, {"struct PlacementObserver", "class PlacementScope"},
        {"FlexTrace", "GridTrace", "FrameSample", "std::map"});
  check("src/ui/element_placement_observer.cpp", 45, {"std::exchange(input.flex_observer, nullptr)",
        "std::exchange(input.grid_observer, nullptr)", "sink_->enter(", "sink_->leave("}, passive);
  check("src/ui/element_flex_line_sizes.cpp", 105, {"!item.props.collapsed) ctx.placement->restore(probe)"});
  check("src/ui/element_flex_absolute.cpp", 85, {"if (!child.flex_item().collapsed)",
        "input.grid_observer = nullptr", "input.flex_observer = nullptr"});
  check("src/ui/observation/owned_children.cpp", 65, {"child->flex_item().collapsed", "grids_ = nullptr"}, passive);
  check("src/ui/observation/placement_trace_internal.hpp", 50, {"class PlacementTrace", "ranges_", "order_"}, passive);
  check("src/ui/observation/placement_trace.cpp", 75, {"PlacementTrace::replace(", "ranges_.size() >= limit_",
        "order_.lower_bound(", "flexes_->discard(", "grids_->discard("}, passive);
  check("src/ui/element_grid_lane_absolute.cpp", 115, {".flex_observer = parent.flex_observer"});
  for (auto path : {"src/ui/runtime_renderer_frame_results.cpp", "src/ui/runtime_window_frame_results.cpp"})
    check(path, 160, {"sample ? sample->flex_observer : nullptr"}, {"FlexTrace", "FlexElement", "FlexSample"});
  check("src/ui/observation/flex_trace_internal.hpp", 50, {"class FlexTrace", "pending_"}, passive);
  check("src/ui/observation/flex_trace.cpp", 110, {"FlexTrace::begin(", "FlexTrace::line(", "FlexTrace::item(",
        "FlexTrace::bind(", "items_left_", "lines_left_", "FlexBox::border(", "flex_samples_incomplete"}, passive);
  check("src/ui/observation/dynamic_tree.cpp", 55, {"flexes_->bind("}, passive);
  check("src/ui/observation/observer.cpp", 275, {"if (state.limits_.max_flex_items)"}, {"layout_css("});
  check("examples/inspector/session.cpp", 100, {"if (flex_mode)", "max_flex_items", "exclude_window("});
  check("examples/inspector/main.cpp", 70, {"--flex", "--flex-smoke"});
  check("examples/inspector/flex_scene.cpp", 80, {"FlexScene::render(", ".css_flex(", "FlexWrap::wrap_reverse"}, passive);
  check("examples/inspector/panel_flex.cpp", 110, {"preview_.outline(", "line.free_space", "line.auto_margin",
        "line.spacing", "item.order"}, passive);
  check("examples/inspector/panel_selection.cpp", 110, {"frame_->flexes", "bounds_candidates(", "Flex bounds"}, passive);
  check("examples/inspector/mcpp.toml", 40, {"panel_flex.cpp", "flex_scene.cpp", "layout_smoke.cpp", "flex_smoke.cpp"});
  check("examples/inspector/layout_smoke.cpp", 110, {"probe.flex(second)", "ticket.frame()", "ticket.pixels()",
        "pixel_rgba8(", "fallback_reason", "last_event_dispatch", "physical=unverified", "panel.selected() != nested"}, passive);
  check("examples/inspector/flex_smoke.cpp", 110, {"LayoutSmoke::flex(", "first.free_space", "first.auto_margin",
        "next.spacing", "matches(point, color", "controls(outer.node, inner.node"}, passive);
  check("scripts/ci/check_preview_experiments.py", 75, {"EDITOR + GRID + FLEX", "Select a flex container"});
  check("tests/ci/preview_experiments_fixture_test.py", 90, {"test_flex_positive_controls("});
  check("tests/ui/mcpp.toml", 220, {"frame_observation_flex_test.cpp", "frame_observation_flex_axes_test.cpp",
        "frame_observation_flex_replacement_test.cpp"});
  check("tests/devtools/mcpp.toml", 60, {"panel_flex_test.cpp"});
  const std::string probe = "tests/header_cleanliness/flex_observation_header_cleanliness.cpp";
  if (!cgpui_test::architecture_registered_sources(CGPUI_SOURCE_ROOT).contains(probe))
    throw std::runtime_error("missing registration: " + probe);
  check(probe, 12, {"#include \"cgpui/ui/observation/flex.hpp\"", "cgpui::FlexSample"});
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
