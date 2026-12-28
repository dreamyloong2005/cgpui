#include "inspector_structure.hpp"

#include <utility>

using inspector_guard::check;

int main() try {
  const auto data = {"PaintList", "FrameSample", "FrameKey", "Renderer", "PlatformEvent", "std::string",
                     "std::function", "thread_local", "shared_ptr", "set_after_", "request_capture("};
  check("include/cgpui/ui/observation/invalidation.hpp", 35,
        {"enum class AsyncOrigin", "struct AsyncInvalidation", "max_entries = 128", "invocation", "order"}, data);
  check("include/cgpui/ui/observation/observer.hpp", 90,
        {"set_async_limit(", "take_async_invalidation(", "set_ui_timing("}, {"AsyncHistory", "thread_local"});
  check("src/ui/observation/observer_state_internal.hpp", 95,
        {"detail::AsyncHistory", "detail::AttemptHistory", "order = 0", "timing_epoch"}, {"thread_local"});
  check("src/ui/observation/attempt_history_internal.hpp", 35,
        {"using AsyncHistory = BoundedHistory<AsyncInvalidation>", "std::vector<Record>"}, data);
  check("src/ui/observation/attempt_history.cpp", 55,
        {"BoundedHistory<AsyncInvalidation>", "epoch != epoch_", "record.order = ++order", "++dropped_"},
        {"push_back(", "emplace_back(", "shared_ptr", "set_after_"});
  check("src/ui/observation/invalidation.cpp", 40,
        {"!attached", "requests.epoch()", "excluded_.contains(", "requests.push(", "record.revision = resource_revision"},
        data);
  check("src/ui/observation/async_scope_internal.hpp", 65,
        {"class AsyncScope", "class CallbackPause", "std::weak_ptr<FrameSink>"}, data);
  check("src/ui/observation/async_scope.cpp", 55,
        {"CallbackPause::~CallbackPause()", "std::exchange(dispatch, nullptr)", "slot_ = parent_",
         "observer->async_stamp()", "sink_.lock()", "observer->invalidate("}, data);
  check("src/ui/runtime_state_diagnostics_internal.hpp", 25,
        {"detail::AsyncScope* async_ = nullptr"}, {"thread_local", "AsyncHistory"});
  for (const auto* file : {"events", "event_windows", "renderer_frame_results", "window_frame_results",
                           "system_appearance", "frame_readiness"})
    check("src/ui/runtime_" + std::string(file) + ".cpp", 160,
          {"detail::CallbackPause"}, {"AsyncHistory", "AsyncInvalidation"});
  for (auto [file, origin] : {std::pair{"scheduling", "deferred"}, {"timers", "timer, fired_id.value"},
                              {"tasks", "task, id.value"}, {"cross_thread_entity", "entity"},
                              {"async_io_completion", "io, completion.id.value"}, {"animation_tick", "animation, id.value"}}) {
    const auto hook = std::string("detail::AsyncScope source(state_->diagnostics, AsyncOrigin::") + origin;
    check("src/ui/runtime_" + std::string(file) + ".cpp", 150, {hook.c_str()},
          {"AsyncHistory", "AsyncInvalidation", "thread_local", "FrameObserver"});
  }
  for (const auto* file : {"invalidation", "window_scheduling"})
    check("src/ui/runtime_" + std::string(file) + ".cpp", 90,
          {"async->request(", "trace->request("}, {"AsyncInvalidation", "FrameObserver"});
  check("tests/ui/mcpp.toml", 220,
        {"async_invalidation_sources_test.cpp", "async_invalidation_scope_test.cpp",
         "async_invalidation_dispatch_test.cpp", "async_invalidation_reentry_test.cpp"});
  check("tests/ui/async_invalidation_sources_test.cpp", 145, {"AsyncOrigin::io", "AsyncOrigin::animation"});
  check("tests/ui/async_invalidation_scope_test.cpp", 145, {"exclude_window(", "miss->order", "observer.reset()"});
  check("tests/ui/async_invalidation_dispatch_test.cpp", 125, {"dispatch_trace(", "native.emit(", "sibling.request_render()"});
  check("tests/ui/async_invalidation_reentry_test.cpp", 145, {"appearance_changed", "try_draw_frame()", "before_publish"});
  check("tests/devtools/shader_async.hpp", 40, {"paired_requests(", "timer.value", "request->invocation", "session.other"});
  check("tests/devtools/native_shader.cpp", 200, {"paired_requests(session, timer, revision, last_invocation)"});
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
