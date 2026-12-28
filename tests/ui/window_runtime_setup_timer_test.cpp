#include "runtime_frame_readiness_test_support.hpp"

// setup_context runs before run() has a root window. No other wake or
// initial redraw should be needed to bootstrap a pending timer.
int main() {
  for (const bool overdue : {false, true}) {
    readiness_test::Fixture f;
    unsigned count = 0;
    const auto repeat = f.runtime.schedule_repeating_timer(10, [&](const auto&) { ++count; });
    const auto cancelled = f.runtime.schedule_timer(1, [&](const auto&) { count += 100; });
    if (!repeat.value || !f.runtime.cancel_timer(cancelled) || f.app.wake_deadline || f.app.wake_requests) return 1;
    f.app.advance(overdue ? 11 : 3);
    const int status = f.run([&] {
      if (overdue) {
        if (!f.require(f.app.wake_requests == 1 && !f.app.wake_deadline, "overdue setup timer not woken")) return;
      } else {
        if (!f.require(f.app.wake_deadline == 10, "setup timer lost elapsed time or never armed")) return;
        f.app.advance(6);
        if (!f.require(f.app.pump() && !count, "early setup timer")) return;
        f.app.advance(1);
      }
      if (!f.require(f.app.pump() && count == 1 && f.app.wake_deadline == 20, "missed or duplicate timer")) return;
      if (!f.require(f.runtime.cancel_timer(repeat) && !f.app.wake_deadline, "cancelled timer still armed")) return;
      f.app.advance(30);
      f.require(f.app.pump() && count == 1 && !f.after_frames, "unexpected frame or extra tick");
    });
    if (status || f.failure || count != 1) return 2;
  }
  return 0;
}
