#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {
using Keys = std::initializer_list<const char*>;

void check(const char* file, int lines, Keys required, Keys forbidden = {}) {
  std::ifstream stream(std::filesystem::path(CGPUI_SOURCE_ROOT) / file);
  if (!stream) throw std::runtime_error(file);
  const std::string source{std::istreambuf_iterator<char>(stream), {}};
  if (std::ranges::count(source, '\n') + !source.ends_with('\n') > lines)
    throw std::runtime_error(std::string(file) + " exceeds module limit");
  for (auto term : required)
    if (!source.contains(term)) throw std::runtime_error(std::string(file) + " missing " + term);
  for (auto term : forbidden)
    if (source.contains(term)) throw std::runtime_error(std::string(file) + " must not contain " + term);
}
} // namespace

int main() {
  try {
    // No payloads, object handles, global log or changes to normal event records.
    check("include/cgpui/ui/observation/dispatch.hpp", 45,
          {"struct DispatchStep", "enum class DispatchStage", "max_steps", "EventResult result",
           "enum class DispatchInvalidation", "elapsed_ns"},
          {"string", "PlatformEvent", "ActionDispatchResult", "shared_ptr", "WindowRuntime", "src/"});
    check("include/cgpui/ui/runtime_events.hpp", 50, {"EventDispatchRecord"}, {"DispatchTrace", "DispatchStep"});
    check("include/cgpui/ui/observation/observer.hpp", 90, {"dispatch_trace(", "set_dispatch_limit("},
          {"DispatchScope", "FrameSink", "thread_local"});
    check("src/ui/observation/dispatch_internal.hpp", 70,
          {"class DispatchScope", "class DispatchReport", "weak_ptr<FrameSink>"}, {"thread_local"});
    check("src/ui/observation/dispatch.cpp", 100,
          {"DispatchScope::~DispatchScope", "DispatchReport::~DispatchReport", "config_.limit",
           "truncated = true", "callback_", "current.epoch"},
          {"thread_local", "set_after_", "action_name", "PlatformEvent", "request_render", "inspector"});
    check("src/ui/observation/dispatch_call_internal.hpp", 75,
          {"if (!scope || scope->sealed_", "class DispatchCall", "DispatchStage::action"},
          {"std::function", "std::string", "PlatformEvent"});
    check("src/ui/observation/dispatch_call.cpp", 40,
          {"steady_clock::now()", "step.elapsed_ns", "scope_.handler_ = outer_"},
          {"system_clock", "set_after_", "WindowRuntime"});
    check("src/ui/runtime_scheduling.cpp", 135, {"WindowRuntime::schedule_redraw("},
          {"WindowRuntime::request_render(", "DispatchInvalidation"});
    check("src/ui/runtime_invalidation.cpp", 65, {"WindowRuntime::request_render(",
          "WindowRuntime::clear_invalidation(", "notify_window_observers()"});
    for (auto file : {"src/ui/runtime_invalidation.cpp", "src/ui/runtime_window_scheduling.cpp"})
      check(file, 90, {"trace->request(", "DispatchInvalidation::render", "DispatchInvalidation::layout",
                       "DispatchInvalidation::paint"}, {"DispatchStep", "steady_clock"});
    for (auto file : {"src/ui/runtime_events.cpp", "src/ui/runtime_event_windows.cpp"})
      check(file, 100, {"detail::DispatchScope"}, {"DispatchStep", "make_shared<DispatchTrace>"});
    for (auto file : {"src/ui/runtime_event_dispatch.cpp", "src/ui/runtime_window_event_state.cpp"})
      check(file, 65, {"detail::DispatchReport", "after_event_callback_"}, {"DispatchTrace", "steps."});
    for (auto file : {"src/ui/runtime_event_route_dispatch.cpp", "src/ui/runtime_window_element_routing.cpp",
                      "src/ui/runtime_gesture_synthesis.cpp"})
      check(file, 160, {"DispatchCall::element("}, {"DispatchTrace", "steps.", "steady_clock"});
    check("src/ui/runtime_action_dispatch.cpp", 100, {"DispatchCall::action("}, {"DispatchTrace", "steps."});
    check("examples/inspector/mcpp.toml", 40, {"timeline_dispatch.cpp", "panel_dispatch.cpp", "session_trace.cpp"});
    check("examples/inspector/session_trace.cpp", 40,
          {"Session::trace_control(", "set_dispatch_limit(", "timeline.paused()"});
    check("examples/inspector/timeline_dispatch.cpp", 50,
          {"Timeline::record(", "HandlerReturn", "step_limit", "observe_input("},
          {"std::string", "shared_ptr", "set_after_", "request_capture"});
    check("examples/inspector/panel_dispatch.cpp", 110, {"dispatch_lines(", "DispatchStage::action", "truncated"},
          {"request_render", "observer->", "timeline.record", "set_after_"});
    check("tests/devtools/mcpp.toml", 60, {"timeline_dispatch_test.cpp"});
    check("tests/ui-testing/mcpp.toml", 40, {"[targets.lab_dispatch_cost]", "dispatch_cost.cpp"});
    check("tests/ui-testing/dispatch_cost.cpp", 175,
          {"operator new(", "dispatch_keystroke(", "set_dispatch_limit(", "paired_on_minus_off"},
          {"request_capture", "sleep_for", "examples/inspector"});
    check("tests/ui/dispatch_trace_test.cpp", 170, {"DispatchStage::click_bubble", "ActionScope::app"});
    check("tests/ui/dispatch_trace_scope_test.cpp", 190, {"exclude_window(", "dispatch_trace(copy)", "max_steps"});
    check("tests/ui/dispatch_trace_invalidation_test.cpp", 180, {"elapsed_ns", "request_layout()", "deferred"});
    check("tests/ui/dispatch_trace_pointer_test.cpp", 90, {"DispatchStage::text_selection", "DispatchStage::scroll"});
    check("tests/ui/dispatch_trace_preflight_test.cpp", 160, {"static_hit(", "bound_key("});
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
  return 0;
}
