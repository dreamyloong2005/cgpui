#include "cgpui/ui/task_group.hpp"
#include "popup_test_support.hpp"

#include <iostream>

namespace {

int exercise(cgpui::WindowRuntime& runtime, cgpui::TaskGroup& other) {
  auto group = runtime.create_task_group();
  auto child = group.create_child_group();
  const auto noop = [](const cgpui::WindowRuntimeContext&) {};
  auto first = group.spawn_task(noop);
  const auto nested = child.spawn_task(noop);
  auto cancelled = group.spawn_task(noop);
  const auto independent = other.spawn_task(noop);
  const auto second = group.spawn_task(noop);
  const auto active = group.spawn_task(noop);
  if (!cancelled.cancel()) return 1;
  for (auto id : {first.id(), nested.id(), independent.id(), second.id()})
    if (!runtime.complete_task(id)) return 2;
  runtime.drain_task_completions();
  if (!first.complete() || !second.complete() || group.task_count() != 5) return 3;

  // The running callback can forget itself and submit the next request.
  cgpui::TaskHandle next;
  bool resubmitted = false;
  const auto queued = group.spawn_task([&](const cgpui::WindowRuntimeContext&) {
    if (group.forget_completed_tasks() != 1) return;
    next = group.spawn_task(noop);
    resubmitted = runtime.complete_task(next.id());
  });
  if (!runtime.complete_task(queued.id()) || group.forget_completed_tasks() != 2 ||
      group.forget_completed_tasks() != 0 || group.task_count() != 4) return 4;
  if (first.complete() || first.active() || first.cancelled() || first.cancel() ||
      runtime.complete_task(first.id()) || second.complete()) return 5;
  if (!active.active() || !cancelled.cancelled() || !nested.complete() ||
      !independent.complete() || group.complete()) return 6;
  const auto stats = runtime.diagnostics_snapshot();
  if (stats.task_count != 5 || stats.completed_task_count != 2 ||
      stats.cancelled_task_count != 1 || stats.queued_task_count != 1 ||
      stats.active_task_count != 1) return 7;
  if (child.forget_completed_tasks() != 1 || !child.complete() ||
      child.task_count() != 0 || group.task_count() != 3) return 8;

  runtime.drain_task_completions();
  if (!resubmitted || !next.complete() || queued.complete() || next.id() == queued.id() ||
      group.forget_completed_tasks() != 1 || group.task_count() != 2) return 9;
  if (!group.cancel() || !active.cancelled() || !group.complete() ||
      !independent.complete() || other.task_count() != 1) return 10;
  return 0;
}
} // namespace

int main() {
  popup_test::Application app;
  int live = 0;
  popup_test::CountingView root(live);
  popup_test::Renderer renderer(true);
  cgpui::TaskGroup other;
  int result = -1;
  {
    cgpui::WindowRuntime runtime(app, root, [&](const auto&)
        -> cgpui::Result<cgpui::Renderer*> { return &renderer; });
    other = runtime.create_task_group();
    app.on_run = [&] { result = exercise(runtime, other); };
    if (runtime.run({}, {.request_initial_redraw = false}) != 0) return 11;
  }
  if (result) std::cerr << "task group history failure: " << result << '\n';
  return other.forget_completed_tasks() == 0 ? result : 12;
}
