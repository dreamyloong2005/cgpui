#include "runtime_window_lifecycle_test_support.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <iostream>

namespace rt = runtime_window_test;
using namespace cgpui;

namespace {
using Change = DispatchInvalidation;

#define CHECK(expr) do { if (!(expr)) { \
  std::cerr << "line " << __LINE__ << ": " #expr "\n"; \
  return false; \
} } while (false)

bool boundaries(WindowRuntime& runtime, rt::Application& app, rt::View& root) {
  FrameObserver observer(runtime);
  observer.set_async_limit(8);
  observer.set_dispatch_limit(8);
  int renders = 0, frames = 0, changes = 0;
  bool ok = true;
  std::shared_ptr<const DispatchTrace> trace;
  root.on_render = [&](const ViewContext& cx) {
    ++renders;
    cx.request_layout();
  };
  runtime.set_after_frame_callback([&](const ViewContext& cx) {
    ++frames;
    cx.request_render();
  });
  runtime.set_system_appearance_callback([&](const SystemAppearanceChange& change) {
    ++changes;
    ok &= change.changed && runtime.invalidation_state().render;
    runtime.request_layout();
  });
  CHECK(app.appearance_changed);
  const auto reenter = [&] {
    ok &= runtime.try_draw_frame().has_value(); // No WindowRedrawRequested event to mask the caller.
    runtime.clear_invalidation();
    app.appearance_changed(SystemAppearanceChange{.changed = true});
  };
  root.on_event = [&](const PlatformEvent&, const ViewContext& cx) {
    reenter();
    cx.request_paint();
    return EventResult::consumed_event();
  };
  runtime.set_after_event_callback([&](const ViewContext& cx, const EventDispatchRecord&) {
    trace = observer.dispatch_trace(cx);
  });
  app.root->emit(rt::key());
  runtime.defer([&](const ViewContext& cx) {
    cx.request_paint();
    reenter();
    cx.request_layout();
  });
  app.wake();
  runtime.set_after_event_callback({});
  runtime.set_after_frame_callback({});
  runtime.set_system_appearance_callback({});
  root.on_render = {};
  root.on_event = {};
  CHECK(ok && renders == 2 && frames == 2 && changes == 2);
  CHECK(trace && trace->invalidation == Change::paint && trace->steps.size() == 1);
  CHECK(trace->steps.front().invalidation == Change::paint);
  const auto a = observer.take_async_invalidation(), b = observer.take_async_invalidation();
  CHECK(a && b && a->origin == AsyncOrigin::deferred && b->origin == a->origin &&
        a->invalidation == Change::paint && b->invalidation == Change::layout &&
        a->invocation && a->invocation == b->invocation && !observer.take_async_invalidation());
  return true;
}

bool replace(WindowRuntime& runtime, rt::NativeState& native, WindowRuntimeId id, bool before_publish) {
  auto observer = std::make_unique<FrameObserver>(runtime);
  observer->set_async_limit(4);
  TaskId task;
  bool valid = false;
  const auto swap_session = [&](const ViewContext& cx) {
    const auto expected = before_publish ? ObservationStatus::pending : ObservationStatus::ready;
    valid = observer->status(id) == expected;
    observer.reset();
    observer = std::make_unique<FrameObserver>(runtime);
    observer->set_async_limit(4);
    observer->set_resource_revision(27);
    // A fresh callback in the same stack must use the new session immediately.
    task = cx.spawn_task([](const ViewContext& later) { later.request_layout(); }).id();
    valid &= runtime.complete_task(task);
    runtime.drain_task_completions();
  };
  if (before_publish) {
    runtime.set_after_render_callback([&](const ViewContext& cx, const RenderRecord&) { swap_session(cx); });
  } else {
    runtime.set_after_frame_callback(swap_session);
  }
  native.emit(WindowRedrawRequested{});
  runtime.set_after_render_callback({});
  runtime.set_after_frame_callback({});
  CHECK(valid && !observer->latest(id) && observer->status(id) == ObservationStatus::unavailable);
  const auto row = observer->take_async_invalidation();
  CHECK(row && row->window == id && row->origin == AsyncOrigin::task && row->source_id == task.value &&
        row->revision == 27 && row->invalidation == Change::layout && !observer->take_async_invalidation());
  native.emit(WindowRedrawRequested{});
  const auto next = observer->latest(id);
  CHECK(next && next->key.present_sequence == 1 && next->resource_revision == 27);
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
  int failure = 1;
  app.on_run = [&] {
    if (!boundaries(runtime, app, root)) return;
    const auto child = runtime.try_open_window(WindowOptions{}.size(200, 120), std::make_unique<rt::View>());
    if (!child || app.children.empty()) return;
    for (const bool early : {true, false}) {
      if (!replace(runtime, *app.root, runtime.root_window_runtime_id(), early) ||
          !replace(runtime, *app.children.back(), child->runtime_id, early)) return;
    }
    failure = 0;
  };
  return runtime.run({}, {.request_initial_redraw = false}) == 0 ? failure : 2;
}
