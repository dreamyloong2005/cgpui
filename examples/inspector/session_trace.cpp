#include "session.hpp"

namespace inspector {

// Neither queue guarantees a frame callback. Merge by observer order, not by window.
bool Session::drain_attempts() {
  if (!observer || !timeline.active() || timeline.paused()) return false;
  bool changed = false;
  auto missed = observer->take_missed_attempt();
  auto pending = observer->take_async_invalidation();
  while (missed || pending) {
    if (pending && (!missed || pending->order < missed->order)) {
      if (timeline.record(*pending)) changed = true;
      pending = observer->take_async_invalidation();
    } else {
      if (timeline.record(*missed)) changed = true;
      missed = observer->take_missed_attempt();
    }
  }
  return changed;
}

void Session::trace_control(TraceControl control) {
  drain_attempts(); // Include outstanding rows when pausing or paging back.
  switch (control) {
    case TraceControl::open: timeline.open(root, other); break;
    case TraceControl::close: timeline.close(); break;
    case TraceControl::pause: timeline.pause(); break;
    case TraceControl::newer: timeline.scroll(-1); break;
    case TraceControl::older: timeline.scroll(1); break;
    case TraceControl::home: timeline.home(); break;
  }
  if (!observer) return;
  const bool recording = timeline.active() && !timeline.paused();
  observer->set_dispatch_limit(recording ? Timeline::step_limit : 0);
  observer->set_attempt_limit(recording ? Timeline::capacity : 0);
  observer->set_async_limit(recording ? Timeline::capacity : 0);
  observer->set_ui_timing(recording);
}
} // namespace inspector
