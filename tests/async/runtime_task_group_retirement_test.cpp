#include "popup_test_support.hpp"

#include <atomic>
#include <chrono>
#include <iostream>
#include <memory>
#include <semaphore>

namespace {
using namespace cgpui;
using namespace std::chrono_literals;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool exercise(WindowRuntime& runtime) {
  const auto snapshot = [&] { return runtime.diagnostics_snapshot(); };
  bool unexpected = false;
  const auto forbidden = [&](const WindowRuntimeContext&) { unexpected = true; };
  auto parent = runtime.create_task_group();
  auto child = parent.create_child_group();
  auto nested = child.spawn_task(forbidden);
  CHECK(!parent.retire() && !child.retire() && nested.active() && parent.task_count() == 1);
  CHECK(parent.cancel() && nested.cancelled() && !parent.retire() && !child.retire());

  auto group = runtime.create_task_group();
  const auto original = group.id();
  auto completed = group.spawn_task([](const auto&) {});
  CHECK(runtime.complete_task(completed.id()));
  runtime.drain_task_completions();
  auto cancelled = group.spawn_task(forbidden);
  CHECK(completed.complete() && cancelled.cancel());

  // The last capture can synchronously query and replace the same facade.
  bool released = false;
  std::shared_ptr<void> capture(nullptr, [&](void*) {
    released = !group.id().value && !group.runtime_shutdown_token().stop_possible() &&
        snapshot().task_group_count == 3 && snapshot().task_count == 2;
    group = runtime.create_task_group();
  });
  auto queued = group.spawn_task([capture, forbidden](const auto& cx) { forbidden(cx); });
  capture.reset();
  auto sibling = runtime.create_task_group();
  auto other = sibling.spawn_task([](const auto&) {});
  CHECK(runtime.complete_task(queued.id()) && runtime.complete_task(other.id()));
  CHECK(snapshot().queued_task_count == 2 && group.retire() && released);
  CHECK(group.id().value > original.value && snapshot().queued_task_count == 1);
  for (auto* handle : {&completed, &cancelled, &queued})
    CHECK(!handle->active() && !handle->complete() && !handle->cancelled() &&
          !handle->cancel() && !runtime.complete_task(handle->id()));
  runtime.drain_task_completions();
  CHECK(!unexpected && other.complete() && nested.cancelled());

  // Both IDs have already been taken out of the completion queue. Retiring
  // in the first callback must suppress the second, including in this batch.
  bool inside = false;
  auto later = group.spawn_task(TaskPriority::low, forbidden);
  auto now = group.spawn_task(TaskPriority::high, [&](const auto&) { inside = group.retire(); });
  CHECK(runtime.complete_task(later.id()) && runtime.complete_task(now.id()));
  runtime.drain_task_completions();
  CHECK(inside && !unexpected && !group.retire() && !now.complete() && !later.complete());
  CHECK(sibling.cancel() && sibling.retire() && snapshot().task_group_count == 2);
  CHECK(snapshot().task_count == 1 && snapshot().cancelled_task_count == 1);
  return true;
}

struct Gate {
  std::binary_semaphore started{0}, release{0}, finished{0};
  std::atomic_bool stopped = false;
};

bool worker(WindowRuntime& runtime) {
  auto group = runtime.create_task_group();
  const auto gate = std::make_shared<Gate>();
  auto task = group.spawn_background_task([gate](TaskCancellationToken token) {
    gate->started.release();
    gate->stopped = gate->release.try_acquire_for(5s) && token.cancellation_requested();
    gate->finished.release();
  }, [](const auto&) {});
  CHECK(gate->started.try_acquire_for(5s) && group.retire());
  CHECK(!runtime.complete_task(task.id()) && !runtime.diagnostics_snapshot().queued_task_count);
  gate->release.release();
  CHECK(gate->finished.try_acquire_for(5s) && gate->stopped && !task.active());
  return true;
}
} // namespace

int main() {
  popup_test::Application app;
  int live = 0;
  popup_test::CountingView root(live);
  popup_test::Renderer renderer(true);
  WindowRuntime runtime(app, root, [&](const auto&) -> Result<Renderer*> { return &renderer; });
  bool passed = false;
  app.on_run = [&] { passed = exercise(runtime) && worker(runtime); };
  return runtime.run({}, {.request_initial_redraw = false}) == 0 && passed ? 0 : 1;
}
