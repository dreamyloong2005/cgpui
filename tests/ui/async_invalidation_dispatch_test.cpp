#include "runtime_window_lifecycle_test_support.hpp"
#include "cgpui/ui/observation/invalidation.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <iostream>

namespace rt = runtime_window_test;
using namespace cgpui;

namespace {
using Change = DispatchInvalidation;

#define CHECK(expr) do { if (!(expr)) { \
  std::cerr << "window " << id.value << ", line " << __LINE__ << ": " #expr "\n"; \
  return false; \
} } while (false)

bool exercise(WindowRuntime& runtime, rt::Application& app, rt::View& view, rt::NativeState& native,
              WindowRuntimeId id, WindowRuntimeId other) {
  FrameObserver observer(runtime);
  const Window target(runtime, id), sibling(runtime, other);
  for (const auto mode : {1, 2, 3}) {
    const bool events = (mode & 1) != 0, record_async = (mode & 2) != 0;
    observer.set_dispatch_limit(events ? 8 : 0);
    observer.set_async_limit(record_async ? 8 : 0);
    TimerId timer;
    std::shared_ptr<const DispatchTrace> trace;
    int ticks = 0, continuations = 0;
    view.on_event = [&](const PlatformEvent&, const ViewContext& cx) {
      timer = cx.schedule_timer(1, [&](const ViewContext& current) {
        ++ticks;
        current.request_render(); // This must not upgrade the synchronous event.
      });
      runtime.advance_time(1);
      cx.request_paint(); // Back in the handler, not the timer or the outer deferred call.
      cx.defer([&](const ViewContext& later) {
        ++continuations;
        later.request_layout();
      });
      return EventResult::consumed_event();
    };
    runtime.set_after_event_callback([&](const ViewContext& cx, const EventDispatchRecord&) {
      trace = observer.dispatch_trace(cx);
      cx.request_render(); // Neither part of the completed event nor the outer callback.
    });
    target.with_context([&](const ViewContext& cx) {
      cx.defer([&](const ViewContext& current) {
        current.request_paint();
        native.emit(rt::key());
        sibling.request_render();
        current.request_layout();
        current.request_render();
      });
    });
    app.wake();
    runtime.set_after_event_callback({});
    view.on_event = {};
    CHECK(timer.value && ticks == 1 && continuations == 1);
    CHECK(static_cast<bool>(trace) == events);
    if (events) {
      CHECK(trace->invalidation == Change::paint && trace->steps.size() == 1);
      CHECK(trace->steps[0].stage == DispatchStage::view && trace->steps[0].invalidation == Change::paint);
    }
    if (record_async) {
      const auto first = observer.take_async_invalidation();
      const auto tick = observer.take_async_invalidation();
      const auto continuation = observer.take_async_invalidation();
      CHECK(first && first->window == id && first->origin == AsyncOrigin::deferred &&
            !first->source_id && first->invocation && first->invalidation == Change::paint);
      CHECK(tick && tick->window == id && tick->origin == AsyncOrigin::timer &&
            tick->source_id == timer.value && tick->invocation != first->invocation &&
            tick->invalidation == Change::render);
      CHECK(continuation && continuation->window == id && continuation->origin == AsyncOrigin::deferred &&
            !continuation->source_id && continuation->invocation != first->invocation &&
            continuation->invocation != tick->invocation && continuation->invalidation == Change::layout);
      const auto resumed = [&](WindowRuntimeId window, Change change) {
        const auto row = observer.take_async_invalidation();
        return row && row->window == window && row->origin == first->origin &&
               row->invocation == first->invocation && row->invalidation == change;
      };
      CHECK(resumed(other, Change::render));
      CHECK(resumed(id, Change::layout));
      CHECK(resumed(id, Change::render));
    }
    CHECK(!observer.take_async_invalidation()); // No synthetic child paints from request lowering.
  }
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
  app.on_run = [&] {
    auto view = std::make_unique<rt::View>();
    auto* child = view.get();
    const auto opened = runtime.try_open_window(WindowOptions{}.size(240, 120), std::move(view));
    if (!opened || app.children.empty()) return;
    const auto a = runtime.root_window_runtime_id(), b = opened->runtime_id;
    failure = exercise(runtime, app, root, *app.root, a, b) &&
              exercise(runtime, app, *child, *app.children.back(), b, a) ? 0 : 1;
  };
  return runtime.run({}, {.request_initial_redraw = false}) == 0 ? failure : 3;
}
