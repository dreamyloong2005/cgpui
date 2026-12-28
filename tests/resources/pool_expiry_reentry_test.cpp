#include "../ui/runtime_frame_readiness_test_support.hpp"
#include "cgpui/app/window.hpp"
#include "cgpui/resources/images.hpp"
#include "cgpui/ui/runtime_context.hpp"

namespace {
using namespace cgpui::resources;
using readiness_test::Fixture;

// A visible budget error belongs to the snapshot, but never starts a
// background task. Every wake and deadline below comes from expiry alone.
void update(Fixture& f, ImagePool& pool, Key key) {
  const Demand item{key, Priority::visible, 1, 16};
  cgpui::Window(f.runtime, f.runtime.root_window_runtime_id()).with_context(
      [&](const cgpui::WindowRuntimeContext& cx) { pool.update(cx, {&item, 1}, {}); });
}

int replace_during_registration(bool cancel) {
  Fixture f;
  const int result = f.run([&] {
    ImagePool pool({700}, {.cache_bytes = 1, .cache_lifetime_ms = 10});
    f.app.on_next_timer_request = [&] {
      // The outer timer exists in WindowRuntime, but its id has not yet
      // returned to the pool. Replace the source and arm a new interval.
      f.app.advance(3);
      pool.reset();
      update(f, pool, 2);
    };
    update(f, pool, 1);
    if (!f.require(f.app.wake_deadline == 13 && pool.error(1).empty() && !pool.error(2).empty(),
                   "retired timer survived a reentrant reset and rearm")) return;
    if (cancel) {
      pool.reset();
      f.require(!f.app.wake_deadline, "outer registration overwrote the replacement timer id");
      return;
    }
    f.app.advance(7);
    if (!f.require(f.app.pump() && !pool.stats().wakeups && f.app.wake_deadline == 13,
                   "old deadline expired the replacement snapshot")) return;
    f.app.advance(3);
    f.require(f.app.pump() && pool.stats().wakeups == 1 && !f.app.wake_deadline,
              "replacement timer did not fire exactly once");
  });
  return result || f.failure || f.errors;
}

int expire_during_registration() {
  Fixture f;
  const int result = f.run([&] {
    ImagePool pool({800}, {.cache_bytes = 1, .cache_lifetime_ms = 10});
    f.app.on_next_timer_request = [&] {
      f.app.advance(10);
      f.app.wake_deadline.reset();
      f.app.emit(f.app.root, cgpui::WindowWakeupRequested{});
    };
    update(f, pool, 1);
    if (!f.require(f.app.pump() && !f.app.wake_deadline && pool.stats().wakeups == 1,
                   "timer did not expire inside registration")) return;
    // The one-shot has already fired: the next update must not cancel a
    // retired timer through its detached runtime, or suppress a fresh arm.
    update(f, pool, 1);
    if (!f.require(f.app.wake_deadline == 20 && pool.stats().failures == 2,
                   "consumed timer prevented a new snapshot")) return;
    f.app.advance(10);
    f.require(f.app.pump() && !f.app.wake_deadline && pool.stats().wakeups == 2,
              "next interval lost after reentrant expiry");
  });
  return result || f.failure || f.errors;
}
} // namespace

int main() {
  if (replace_during_registration(false)) return 1;
  if (replace_during_registration(true)) return 2;
  if (expire_during_registration()) return 3;
  return 0;
}
