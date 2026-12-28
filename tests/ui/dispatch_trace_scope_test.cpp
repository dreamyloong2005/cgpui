#include "runtime_window_lifecycle_test_support.hpp"
#include "cgpui/ui/observation/dispatch.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <iostream>
#include <limits>
#include <variant>

namespace rt = runtime_window_test;
using namespace cgpui;

namespace {

#define CHECK(expr) do { if (!(expr)) { \
  std::cerr << "line " << __LINE__ << ": " #expr "\n"; \
  return false; \
} } while (false)

struct Sample {
  WindowRuntimeId window;
  EventKind event;
  std::shared_ptr<const DispatchTrace> trace;
};

bool exercise(WindowRuntime& runtime, rt::View& root, rt::Application& app) {
  const auto a = runtime.root_window_runtime_id();
  const auto opened = runtime.try_open_window(WindowOptions{}.size(240, 120), std::make_unique<rt::View>());
  CHECK(opened && !app.children.empty());
  const auto b = opened->runtime_id;
  const auto child = app.children.back();
  FrameObserver observer(runtime);
  std::vector<Sample> samples;
  bool isolated = true;
  int deferred = 0;
  const auto send = [&](rt::NativeState& native, PlatformEvent event) {
    samples.clear();
    runtime.set_after_event_callback([&](const ViewContext& cx, const EventDispatchRecord& e) {
      auto trace = observer.dispatch_trace(cx);
      samples.push_back({cx.window_runtime_id, e.event_kind, trace});
      if (trace) {
        const auto copy = cx;
        isolated &= !observer.dispatch_trace(copy);
      }
      if (e.event_kind != EventKind::native_menu_command) return;
      Window(runtime, a).with_context([&](const ViewContext& other) {
        isolated &= !observer.dispatch_trace(other);
      });
      child->emit(WindowMoved{});
      isolated &= observer.dispatch_trace(cx) == trace;
      // An action in an after-event callback belongs to neither the completed
      // menu command nor the key handler that initiated the nested dispatch.
      (void)cx.dispatch_action("after");
    });
    native.emit(event);
    runtime.set_after_event_callback({});
  };

  send(*app.root, rt::key());
  CHECK(samples.size() == 1 && !samples.front().trace);
  observer.set_dispatch_limit(8);
  send(*child, rt::key());
  CHECK(samples.size() == 1 && samples.front().window == b);
  const auto retained = samples.front().trace;
  CHECK(retained && retained->steps.size() == 1 && !retained->truncated);
  CHECK(retained->steps[0].stage == DispatchStage::view && retained->steps[0].view == opened->root_view_id);
  Window(runtime, b).with_context([&](const ViewContext& later) {
    isolated &= !observer.dispatch_trace(later);
  });

  // Root key -> child menu -> root capture event. The menu's after-event
  // callback reenters the child with a lifecycle notification as well.
  runtime.register_window_action("after", [](const ViewContext&) { return EventResult::consumed_event(); });
  runtime.register_window_action("nested", [native = app.root](const ViewContext&) {
    native->emit(PointerCaptureChanged{.captured = false});
    return EventResult::consumed_event();
  });
  root.on_event = [&](const PlatformEvent& event, const ViewContext& cx) {
    isolated &= !observer.dispatch_trace(cx);
    if (!std::holds_alternative<KeyboardKey>(event)) return EventResult::unhandled();
    child->emit(NativeMenuCommand{.action_name = "nested"});
    cx.defer([&](const ViewContext& later) {
      ++deferred;
      isolated &= !observer.dispatch_trace(later);
    });
    return EventResult::cancelled_event();
  };
  send(*app.root, rt::key());
  root.on_event = {};
  CHECK(isolated && deferred == 1 && samples.size() == 4);
  CHECK(samples[0].window == a && samples[0].event == EventKind::pointer_capture_changed);
  CHECK(samples[1].window == b && samples[1].event == EventKind::native_menu_command);
  CHECK(samples[2].window == b && samples[2].event == EventKind::window_moved && !samples[2].trace);
  CHECK(samples[3].window == a && samples[3].event == EventKind::keyboard_key);
  for (const auto index : {0, 1, 3}) {
    const auto& trace = samples[index].trace;
    CHECK(trace && !trace->truncated && trace->steps.size() == 1);
  }
  const auto& capture = samples[0].trace->steps[0];
  const auto& menu = samples[1].trace->steps[0];
  const auto& key = samples[3].trace->steps[0];
  CHECK(capture.stage == DispatchStage::view && !capture.result.consumed);
  CHECK(menu.stage == DispatchStage::action && menu.action == ActionScope::window);
  CHECK(menu.result.consumed && !menu.result.cancelled && !menu.element && !menu.view);
  CHECK(key.stage == DispatchStage::view && key.result.cancelled && capture.view == key.view);

  // Restarting a recording while a handler is on the stack cannot reveal
  // a partial trace from the previous recording, even at the same limit.
  root.on_event = [&](const PlatformEvent&, const ViewContext& cx) {
    (void)cx.dispatch_action("after");
    observer.set_dispatch_limit(0);
    observer.set_dispatch_limit(8);
    return EventResult::unhandled();
  };
  send(*app.root, rt::key());
  root.on_event = {};
  CHECK(samples.size() == 1 && !samples.front().trace);

  observer.set_dispatch_limit(std::numeric_limits<std::size_t>::max());
  root.on_event = [](const PlatformEvent&, const ViewContext& cx) {
    for (std::size_t i = 0; i < DispatchTrace::max_steps; ++i) (void)cx.dispatch_action("after");
    return EventResult::unhandled();
  };
  send(*app.root, rt::key());
  root.on_event = {};
  CHECK(isolated && samples.size() == 1 && samples.front().trace && samples.front().trace->truncated);
  CHECK(samples.front().trace->steps.size() == DispatchTrace::max_steps);
  CHECK(samples.front().trace->steps.back().action == ActionScope::window);

  observer.exclude_window(b);
  send(*child, rt::key());
  CHECK(samples.size() == 1 && !samples.front().trace);
  send(*app.root, rt::key());
  CHECK(samples.size() == 1 && samples.front().trace);
  observer.set_dispatch_limit(0);
  send(*app.root, rt::key());
  CHECK(samples.size() == 1 && !samples.front().trace);
  CHECK(retained->steps.size() == 1 && retained->steps[0].view == opened->root_view_id);
  return true;
}

} // namespace

int main() {
  rt::Application app;
  rt::View root;
  std::vector<std::unique_ptr<rt::Renderer>> renderers;
  WindowRuntime runtime(app, root, [&](const auto&) -> Result<Renderer*> {
    renderers.push_back(std::make_unique<rt::Renderer>(app.last_created));
    return renderers.back().get();
  });
  int failure = 2;
  app.on_run = [&] { failure = exercise(runtime, root, app) ? 0 : 1; };
  return runtime.run({}, {.request_initial_redraw = false}) == 0 ? failure : 3;
}
