#include "runtime_frame_readiness_test_support.hpp"
#include "cgpui/ui/observation/invalidation.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <limits>
#include <utility>

namespace {
using namespace cgpui;
using readiness_test::Fixture;

bool history() {
  Fixture f;
  FrameObserver observer(f.runtime);
  const int result = f.run([&] {
    const auto run = [&](DeferredCallback callback) {
      f.runtime.defer(std::move(callback));
      f.app.emit(f.app.root, WindowWakeupRequested{});
    };
    const auto paint = [](const ViewContext& cx) { cx.request_paint(); };
    run(paint);
    f.require(!observer.take_async_invalidation(), "async history must default to off");
    run([&](const ViewContext& cx) {
      observer.set_async_limit(1);
      cx.request_render();
    });
    f.require(!observer.take_async_invalidation(), "opt in cannot capture an in-flight callback");
    run(paint);
    run([&](const ViewContext& cx) {
      cx.request_paint();
      observer.set_async_limit(0);
      observer.set_async_limit(1);
      cx.request_layout();
    });
    f.require(!observer.take_async_invalidation(), "cleared or restarted callback leaked");
    run(paint);
    const auto clean = observer.take_async_invalidation();
    f.require(clean && !clean->dropped && !observer.take_async_invalidation(), "stale loss after restart");
    observer.set_async_limit(std::numeric_limits<std::size_t>::max());
    constexpr auto cap = AsyncInvalidation::max_entries;
    static_assert(cap == 128);
    run([&](const ViewContext& cx) {
      for (std::size_t i = 0; i < cap + 3; ++i) {
        observer.set_resource_revision(i);
        if (i == cap) observer.set_async_limit(cap); // Same effective limit, even in flight.
        cx.request_paint();
      }
    });
    std::uint64_t invocation = 0;
    for (std::size_t i = 0; i < cap; ++i) {
      const auto row = observer.take_async_invalidation();
      if (!f.require(row && row->revision == i + 3 && row->dropped == (i == 0 ? 3u : 0u) &&
                     row->invocation && (!i || invocation == row->invocation),
                     "bounded history must report loss once; revision belongs to the request")) return;
      invocation = row->invocation;
    }
    f.require(!observer.take_async_invalidation(), "hard limit exceeded");
    run(paint);
    observer.set_async_limit(2);
    f.require(!observer.take_async_invalidation(), "capacity change must clear history");
    observer.set_attempt_limit(1);
    run(paint);
    f.app.root->present_error = ErrorCode::frame_retry_required;
    f.require(!f.runtime.try_draw_frame(), "expected a missed present between requests");
    run(paint);
    // Read the queues separately; order must describe production, not consumption.
    const auto a = observer.take_async_invalidation(), b = observer.take_async_invalidation();
    const auto miss = observer.take_missed_attempt();
    f.require(a && b && miss && a->order && a->order < miss->order && miss->order < b->order,
              "missed draws and requests must share session order");
    run(paint);
  });
  const auto retained = observer.take_async_invalidation();
  return !result && !f.failure && retained && !retained->dropped && !observer.take_async_invalidation();
}

bool targets() {
  Fixture f;
  FrameObserver observer(f.runtime);
  observer.set_async_limit(8);
  const int result = f.run([&] {
    const auto tool = f.open_child(), retired = f.open_child();
    if (!tool || !retired) return;
    const Window excluded(f.runtime, f.id(tool)), stale(f.runtime, f.id(retired));
    observer.exclude_window(f.id(tool));
    f.app.emit(retired, WindowCloseRequested{});
    f.require(excluded.active() && !stale.active(), "test windows not isolated");
    f.runtime.request_layout(); // Direct calls are not async refreshes.
    f.runtime.defer([&](const ViewContext& cx) {
      stale.request_render();
      stale.request_paint();
      excluded.request_layout();
      cx.request_paint();
    });
    f.app.emit(f.app.root, WindowWakeupRequested{});
    f.runtime.request_render(); // The previous scope must have unwound.
    const auto row = observer.take_async_invalidation();
    f.require(row && row->window == f.id(f.app.root) && row->invalidation == DispatchInvalidation::paint &&
              !observer.take_async_invalidation(), "excluded, stale or synchronous request was attributed");
  });
  return !result && !f.failure;
}

bool detach() {
  Fixture f;
  auto observer = std::make_unique<FrameObserver>(f.runtime);
  observer->set_async_limit(8);
  const int result = f.run([&] {
    (void)f.runtime.schedule_timer(1, [&](const ViewContext& cx) {
      cx.request_paint();
      observer.reset();
      cx.request_layout();
      observer = std::make_unique<FrameObserver>(f.runtime);
      observer->set_async_limit(8);
      cx.request_render();
    });
    const auto next = f.runtime.schedule_timer(2, [](const ViewContext& cx) { cx.request_paint(); });
    f.runtime.advance_time(2);
    const auto row = observer->take_async_invalidation();
    f.require(row && row->source_id == next.value && row->origin == AsyncOrigin::timer &&
              !observer->take_async_invalidation(), "replacement observer inherited old invocation");
  });
  return !result && !f.failure;
}
} // namespace

int main() {
  if (!history()) return 1;
  if (!targets()) return 2;
  if (!detach()) return 3;
  return 0;
}
