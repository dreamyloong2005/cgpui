#include "session.hpp"

#include "panel.hpp"
#include "cgpui/prelude.hpp"

namespace inspector {
using namespace cgpui;

void Session::attach(AppContext& context, bool smoke) {
  smoke_ = smoke ? Smoke::first : Smoke::disabled;
  root = target = context.runtime.root_window_runtime_id();
  other = context.open_window(WindowOptions{}.title(scene_title(true)).size(400, 240),
                              make_scene(true)).runtime_id;
  tool = context.open_window(WindowOptions{}.title("CGPUI   /   Frame inspector")
      .size(840, 588).resizable(false), std::make_unique<Panel>(*this)).runtime_id;
  ObservationLimits limits{.max_paint_commands = 4096};
  if (grid_mode) limits.max_grid_tracks = 4096;
  if (flex_mode) limits.max_flex_items = 4096;
  observer = std::make_unique<FrameObserver>(context.runtime, limits);
  observer->exclude_window(tool);
  context.runtime.set_after_frame_callback([this](const ViewContext& cx) { after_frame(cx); });
  context.runtime.set_after_event_callback([this](const ViewContext& cx, const EventDispatchRecord& e) {
    const bool closing = e.event_kind == EventKind::window_close_requested;
    if (closing && cx.window_runtime_id == tool) return trace_control(TraceControl::close);
    const bool drained = drain_attempts();
    const auto trace = observer && timeline.active() && !timeline.paused() ? observer->dispatch_trace(cx) : nullptr;
    const bool recorded = timeline.record(cx.window_runtime_id, e, &cx.input, trace.get());
    if (closing && cx.window_runtime_id == other && (recorded || other == target)) {
      // Close dispatch precedes observer retirement. A synchronous redraw can
      // otherwise leave a retired screenshot labelled as the current frame.
      (void)cx.runtime.schedule_timer(1, [panel = tool](const ViewContext& tick) {
        Window window(tick.runtime, panel);
        if (window.active()) window.request_render();
      });
    } else if (recorded || drained) {
      Window(cx.runtime, tool).request_render();
    }
  });
}

void Session::capture(WindowRuntime& runtime, bool switch_window) {
  ticket.cancel();
  if (switch_window) target = target == root ? other : root;
  ticket = observer->request_capture(runtime, target);
  update_panel_ = ticket.status() == CaptureStatus::pending;
  was_live_ = ticket.status() == CaptureStatus::ready;
  Window(runtime, tool).request_render();
}

void Session::after_frame(const ViewContext& cx) {
  if (!observer) return;
  Window panel(cx.runtime, tool);
  if (!panel.active()) {
    stop(cx.runtime);
    if (smoke_ != Smoke::disabled) cx.application.quit();
    return;
  }
  if (!started_) {
    if (cx.window_runtime_id != root) return;
    started_ = true;
    if (!live_path.empty()) watch(cx);
    capture(cx.runtime, false);
    return;
  }
  if (cx.window_runtime_id == tool) {
    if (smoke_ != Smoke::disabled && ticket.status() != CaptureStatus::pending) verify_panel(cx);
    return;
  }
  if (timeline.active()) {
    if (timeline.paused()) return;
    const bool drained = drain_attempts();
    bool presented = false;
    if (observer->status(cx.window_runtime_id) == ObservationStatus::ready) {
      const auto current = observer->latest(cx.window_runtime_id);
      presented = current && timeline.record(*current);
    }
    if (presented || drained) panel.request_render();
    return;
  }
  // A newer target frame downgrades the displayed snapshot to geometry only.
  // No automatic readback on pointer movement or animation.
  if (cx.window_runtime_id != target) return;
  const bool live = ticket.frame() && ticket.frame() == observer->latest(target);
  if (update_panel_ || live != was_live_) {
    update_panel_ = false;
    was_live_ = live;
    panel.request_render();
  }
}

} // namespace inspector
