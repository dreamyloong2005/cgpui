#include "runtime_frame_readiness_test_support.hpp"

// Linux pumps broadcast one wake to every native window. It is scheduler
// traffic, not a view event. A diagnostic redraw must never feed back into it.
int main() {
  readiness_test::Fixture f;
  unsigned events = 0, timers = 0;
  const int status = f.run([&] {
    const auto child = f.open_child();
    if (!child) return;
    f.runtime.set_after_event_callback([&, child](const cgpui::ViewContext& cx, const cgpui::EventDispatchRecord& event) {
      ++events;
      f.require(cx.window_runtime_id == f.id(child) && event.event_kind == cgpui::EventKind::keyboard_key,
                "internal wakeup was routed into a view");
    });
    const auto timer = f.runtime.schedule_timer(1, [&](const auto&) { ++timers; });
    if (!f.require(timer.value != 0, "missing timer")) return;
    f.app.advance(1);
    f.app.emit(child, cgpui::WindowWakeupRequested{});
    if (!f.require(timers == 0 && events == 0, "child wakeup dispatched input or ran the root timer")) return;
    f.app.emit(f.app.root, cgpui::WindowWakeupRequested{});
    f.app.emit(child, cgpui::WindowWakeupRequested{});
    if (!f.require(timers == 1 && events == 0, "broadcast serviced more than once")) return;
    f.app.emit(child, cgpui::KeyboardKey{.key_code = 39});
    f.require(events == 1, "real child input no longer routed");
    f.runtime.set_after_event_callback({});
  });
  return status || f.failure ? 1 : 0;
}
