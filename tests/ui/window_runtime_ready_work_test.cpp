#include "runtime_frame_readiness_test_support.hpp"
#include "cgpui/app/window.hpp"
#include "cgpui/ui/cross_thread_entity.hpp"
#include "cgpui/ui/test_context.hpp"

#include <thread>
#include <vector>

namespace {
using namespace cgpui;
using readiness_test::Fixture;

enum class Setup { idle, deferred, task, io, combined };

bool startup(Setup mode) {
  Fixture f;
  std::vector<int> delivered, expected;
  if (mode == Setup::io || mode == Setup::combined) {
    auto hook = f.runtime.create_async_io_hook([&](const auto&, const auto&) { delivered.push_back(1); });
    if (!hook.notify({})) return false;
    expected.push_back(1);
  }
  if (mode == Setup::task || mode == Setup::combined) {
    auto task = f.runtime.spawn_task([&](const auto&) { delivered.push_back(2); });
    if (!f.runtime.complete_task(task.id())) return false;
    expected.push_back(2);
  }
  if (mode == Setup::combined) {
    (void)f.runtime.schedule_timer(2, [&](const auto&) { delivered.push_back(3); });
    (void)f.runtime.schedule_timer(9, [&](const auto&) { delivered.push_back(5); });
    f.app.advance(3);
    expected.push_back(3);
  }
  if (mode == Setup::deferred || mode == Setup::combined) {
    f.runtime.defer([&](const auto&) { delivered.push_back(4); });
    expected.push_back(4);
  }
  // An earlier platform loop may have consumed the post before a root existed.
  if (!f.app.pump() || !delivered.empty()) return false;
  const unsigned before = f.app.wake_requests;
  const int status = f.run([&] {
    f.require(f.app.wake_requests == before + (mode != Setup::idle), "missing or duplicate startup wake");
    f.require(delivered.empty(), "setup work ran inline before the event loop");
    f.require(f.app.pump() && delivered == expected, "ready work lost or out of order");
    if (mode == Setup::combined) {
      f.require(f.app.wake_deadline == 9, "future timer not rearmed at original deadline");
      f.app.advance(6);
      expected.push_back(5);
      f.require(f.app.pump() && delivered == expected, "future timer missed");
    }
    const unsigned active = f.app.wake_requests;
    f.runtime.defer([&](const auto&) { delivered.push_back(6); });
    expected.push_back(6);
    f.require(f.app.wake_requests == active + 1 && f.app.pump() && delivered == expected,
              "active defer must post once");
  });
  return !status && !f.failure && !f.after_frames;
}

bool parked_entity() {
  Fixture f;
  const int status = f.run([&] {
    Window(f.runtime, f.runtime.root_window_runtime_id()).with_context([&](const ViewContext& cx) {
      const auto access = cx.async_context().entity(cx.new_entity<int>(10));
      const auto owner = std::this_thread::get_id();
      int updated = 0, completed = 0, future = 0;
      bool submitted = false;
      const auto timer = cx.schedule_timer(10, [&](const auto&) { ++future; });
      std::thread worker([&] {
        submitted = access.update([&](int& value, const ViewContext&) {
          if (std::this_thread::get_id() == owner) updated = ++value;
        }, [&](CrossThreadEntityAccessStatus result, const ViewContext&) {
          if (result == CrossThreadEntityAccessStatus::updated) ++completed;
        });
      });
      worker.join();
      f.require(submitted && !updated && !completed, "entity operation should still be queued");
      cx.test_context().run_until_parked();
      f.require(updated == 11 && completed == 1 && !future, "park skipped entity or advanced time");
      f.require(f.runtime.cancel_timer(timer), "future timer consumed");
      f.require(f.app.pump() && completed == 1, "stale wake replayed entity operation");
    });
  });
  return !status && !f.failure;
}

bool between_runs() {
  Fixture f;
  CrossThreadEntity<int> access;
  if (f.run([&] {
        Window(f.runtime, f.runtime.root_window_runtime_id()).with_context([&](const ViewContext& cx) {
          access = cx.async_context().entity(cx.new_entity<int>(42));
        });
      }) || access.empty()) return false;
  const auto owner = std::this_thread::get_id();
  int delivered = 0;
  auto task = f.runtime.spawn_task([&](const auto&) {
    if (owner == std::this_thread::get_id()) ++delivered;
  });
  const auto before = f.app.wake_requests;
  bool accepted = false;
  std::thread worker([&] {
    accepted = f.runtime.complete_task(task.id()) && access.read([&](const int& value, const auto&) {
      if (owner == std::this_thread::get_id() && value == 42) ++delivered;
    });
  });
  worker.join();
  // As with I/O, posting does not consult the UI thread's native window or
  // lifecycle flags. A lost pre-bind post must not lose the actual work.
  if (!accepted || f.app.wake_requests != before + 2 || !f.app.pump() || delivered) return false;
  return !f.run([&] { f.require(f.app.pump() && delivered == 2, "lost work between runs"); }) && !f.failure;
}
} // namespace

int main() {
  if (!parked_entity()) return 1;
  if (!between_runs()) return 7;
  for (const auto mode : {Setup::idle, Setup::deferred, Setup::task, Setup::io, Setup::combined})
    if (!startup(mode)) return 2 + static_cast<int>(mode);
}
