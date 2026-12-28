#include "runtime_frame_readiness_test_support.hpp"
#include "cgpui/ui/async_io_hook.hpp"
#include "cgpui/ui/cross_thread_entity.hpp"
#include "cgpui/ui/observation/invalidation.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <cstddef>
#include <thread>
#include <type_traits>

namespace {
using namespace cgpui;
using Change = DispatchInvalidation;
using readiness_test::Fixture;

static_assert(std::is_trivially_copyable_v<AsyncInvalidation>);

bool completions() {
  Fixture f;
  FrameObserver observer(f.runtime);
  observer.set_async_limit(16);
  const int result = f.run([&] {
    const auto child = f.open_child();
    if (!child) return;
    const auto root = f.id(f.app.root), target = f.id(child);
    TaskHandle task;
    std::weak_ptr<int> lifetime;
    Window(f.runtime, target).with_context([&](const ViewContext& cx) {
      auto capture = std::make_shared<int>(4);
      lifetime = capture;
      task = cx.spawn_task([capture](const ViewContext& current) {
        if (*capture == 4) current.request_render();
        current.defer([](const ViewContext& later) { later.request_layout(); });
      });
    });
    const auto io = f.runtime.create_async_io_hook([](const ViewContext& cx, const AsyncIoResult& data) {
      if (data && data->size() == 1) cx.request_paint();
    });
    f.require(io.notify({std::byte{42}}) && f.runtime.complete_task(task.id()), "completion submission");
    Window(f.runtime, root).with_context([&](const ViewContext& cx) {
      const auto access = cx.async_context().entity(cx.new_entity<int>(2));
      bool submitted = false;
      std::thread worker([&] {
        submitted = access.update([](int& value, const ViewContext& current) {
          if (++value == 3) current.request_layout();
        }, [](CrossThreadEntityAccessStatus status, const ViewContext& current) {
          if (status == CrossThreadEntityAccessStatus::updated) current.request_render();
        });
      });
      worker.join();
      f.require(submitted, "worker update not accepted");
    });
    f.require(!observer.take_async_invalidation(), "enqueuing work is not a refresh");
    f.app.emit(f.app.root, WindowWakeupRequested{});
    f.require(lifetime.expired(), "queued history retained the completed task callback");
    const auto take = [&](WindowRuntimeId id, AsyncOrigin origin, std::uint64_t source, Change change) {
      const auto row = observer.take_async_invalidation();
      f.require(row && row->window == id && row->origin == origin && row->source_id == source &&
                row->invocation && row->invalidation == change && !row->dropped && !row->revision,
                "wrong completion order, target, source or change");
      return row ? row->invocation : 0;
    };
    const auto a = take(root, AsyncOrigin::io, io.id().value, Change::paint);
    const auto b = take(target, AsyncOrigin::task, task.id().value, Change::render);
    const auto c = take(root, AsyncOrigin::entity, 0, Change::layout);
    const auto d = take(root, AsyncOrigin::entity, 0, Change::render);
    const auto e = take(target, AsyncOrigin::deferred, 0, Change::layout);
    f.require(a != b && b != c && c == d && d != e && e != b && !observer.take_async_invalidation(),
              "each operation gets one invocation; a deferred continuation gets its own");
  });
  return !result && !f.failure;
}

bool ticks() {
  Fixture f;
  FrameObserver observer(f.runtime);
  observer.set_async_limit(8);
  const int result = f.run([&] {
    const auto paint = [](const ViewContext& cx, const AnimationSnapshot&) { cx.request_paint(); };
    (void)f.runtime.start_animation({}, paint);
    f.require(!observer.take_async_invalidation(), "zero duration animation ran synchronously");
    const auto timer = f.runtime.schedule_repeating_timer(3, [&](const ViewContext& cx) {
      cx.request_layout();
      (void)cx.start_animation({}, paint);
    });
    f.runtime.advance_time(6);
    f.require(f.runtime.cancel_timer(timer), "cancel repeating timer");
    const auto animation = f.runtime.start_animation({.duration_ms = 32}, paint);
    f.runtime.advance_time(16);
    f.runtime.advance_time(16);
    std::uint64_t previous = 0;
    for (int i = 0; i < 2; ++i) {
      const auto tick = observer.take_async_invalidation(), nested = observer.take_async_invalidation();
      if (!f.require(tick && nested && tick->origin == AsyncOrigin::timer && nested->origin == tick->origin &&
                     tick->source_id == timer.value && nested->source_id == timer.value &&
                     tick->invocation && tick->invocation != previous && tick->invocation == nested->invocation &&
                     tick->invalidation == Change::layout && nested->invalidation == Change::paint,
                     "repeating timer and immediate animation must share only the current tick")) return;
      previous = tick->invocation;
    }
    for (int i = 0; i < 2; ++i) {
      const auto row = observer.take_async_invalidation();
      if (!f.require(row && row->origin == AsyncOrigin::animation && row->source_id == animation.id().value &&
                     row->invocation && row->invocation != previous && row->invalidation == Change::paint,
                     "animation tick must shadow its internal timer")) return;
      previous = row->invocation;
    }
    f.require(animation.complete() && !observer.take_async_invalidation(), "duplicate animation request");
  });
  return !result && !f.failure;
}
} // namespace

int main() {
  if (!completions()) return 1;
  if (!ticks()) return 2;
  return 0;
}
