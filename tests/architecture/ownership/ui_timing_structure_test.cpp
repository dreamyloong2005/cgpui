#include "inspector_structure.hpp"

using inspector_guard::check;

namespace {
void ordered(const std::string& source, inspector_guard::Keys sequence) {
  std::size_t offset = 0;
  for (const auto* key : sequence) {
    offset = source.find(key, offset);
    if (offset == std::string::npos)
      throw std::runtime_error(std::string("missing or misplaced timing boundary: ") + key);
    ++offset;
  }
}
} // namespace

int main() try {
  const auto isolated = {"Renderer", "FrameSample", "WindowRuntime", "CaptureTicket", "thread_local",
                         "std::function", "std::vector", "shared_ptr", "set_after_"};
  check("include/cgpui/ui/observation/timing.hpp", 25,
        {"struct UiTimings", "build_ns", "layout_ns", "paint_ns", "submit_ns"}, isolated);
  check("include/cgpui/ui/observation/frame.hpp", 60, {"std::optional<UiTimings> ui_timings"},
        {"chrono", "UiClock"});
  check("src/ui/observation/timing_internal.hpp", 40,
        {"class UiClock", "std::chrono::steady_clock", "bool enabled_ = false"}, isolated);
  const auto clock = check("src/ui/observation/timing.cpp", 60,
                           {"UiClock::result()", "std::chrono::nanoseconds", "std::nullopt"}, isolated);
  ordered(clock, {"UiClock::begin()", "if (!enabled_) return", "Clock::now()",
                  "UiClock::end(", "if (!enabled_) return", "Clock::now()"});
  check("src/ui/observation/sink_internal.hpp", 100, {"UiClock timing"});
  check("src/ui/observation/observer.cpp", 275,
        {"set_ui_timing(", "timing.enable()", "timing.result()"}, {"steady_clock", "set_after_"});

  const auto forbidden = {"Clock::now(", "std::chrono", "set_ui_timing("};
  for (bool child : {false, true}) {
    const auto frame = check(child ? "src/ui/runtime_window_frame_results.cpp"
                                   : "src/ui/runtime_renderer_frame_results.cpp",
                             child ? 120 : 160, {"if (sample) sample->timing.begin()"}, forbidden);
    ordered(frame, {"sink->begin(", "timing.begin()",
                    child ? "view.supports_static_render()" : "install_static_render_tree(",
                    ".render(render_context)", "timing.end(&UiTimings::build_ns)",
                    "after_render_callback_", "timing.begin()",
                    child ? "update_platform_accessibility_tree_for_record(" : "layout_element_tree_with_animations(",
                    child ? "publish_element_tree_for_record(" : "apply_focused_text_ime_placement(",
                    "timing.end(&UiTimings::layout_ns)", "sample->stage(", "render_view(",
                    "sample->publish("});
  }
  const auto draw = check("src/ui/render_view.cpp", 110, {"if (sample) sample->timing.begin()"}, forbidden);
  ordered(draw, {"renderer.begin_frame()", "sample->begin_paint(", "timing.begin()", "view.paint(",
                 "element_tree->paint(", "timing.end(&UiTimings::paint_ns)", "timing.begin()",
                 "image_invalidations()", "image_uploads()", "submit_paint_command_to_frame(",
                 "timing.end(&UiTimings::submit_ns)", "sample->before_present(", "(*frame)->present()"});
  check("tests/ui/mcpp.toml", 220, {"ui_timing_runtime_test.cpp"});
  check("tests/ui/ui_timing_runtime_test.cpp", 130,
        {"set_ui_timing(false)", "on_present", "exclude_window(", "frame_not_ready"}, {"sleep_for"});
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
