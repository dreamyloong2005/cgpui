#include "inspector_structure.hpp"

using inspector_guard::check;

int main() try {
  check("examples/inspector/mcpp.toml", 40, {"timeline_async.cpp", "panel_async.cpp"});
  check("examples/inspector/timeline.hpp", 85, {"observation/invalidation.hpp", "const cgpui::AsyncInvalidation&"},
        {"FrameObserver", "std::string", "shared_ptr"});
  check("examples/inspector/timeline_async.cpp", 25,
        {"Timeline::record(", "accepts(request.window)", "request.invocation", "DispatchInvalidation::none", "push("},
        {"std::string", "PaintList", "FrameObserver", "set_after_", "request_render", "async_lines("});
  check("examples/inspector/panel_async.hpp", 20, {"struct AsyncInvalidation;", "async_lines("},
        {"switch (", "session.hpp", "timeline.hpp"});
  check("examples/inspector/panel_async.cpp", 40,
        {"async_lines(", "AsyncOrigin::animation", "request.invocation", "request.dropped", "invalidation_label("},
        {"FrameSample", "FrameObserver", "PaintList", "take_async_", "set_after_", "request_render"});
  check("examples/inspector/panel_dispatch.cpp", 110, {"invalidation_label(", "DispatchInvalidation::paint"});
  check("examples/inspector/panel_timeline.cpp", 155, {"async_lines(", "Async request"},
        {"take_async_invalidation(", "AsyncOrigin::"});
  check("examples/inspector/session_trace.cpp", 40,
        {"take_async_invalidation()", "take_missed_attempt()", "pending->order < missed->order",
         "set_async_limit(recording ? Timeline::capacity : 0)"},
        {"set_after_", "schedule_", "request_render", "async_lines(", "push_back("});
  check("tests/devtools/mcpp.toml", 60, {"timeline_async_test.cpp"});
  check("tests/devtools/timeline_async_test.cpp", 155,
        {"is_trivially_copyable_v<Entry>", "TestApp", "schedule_timer(", "TraceControl::older",
         "PaintCommandKind::image", "take_async_invalidation()", "attempt.order", "event->order"});
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
