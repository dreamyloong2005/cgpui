#include "ui_internal.hpp"

namespace cgpui {

void WindowRuntime::set_root_redraw_scheduled(bool scheduled) {
  if (WindowRuntimeRecord* record =
          find_window_runtime_record(state_->windows.root_window_runtime_id_);
      record != nullptr) {
    record->redraw_scheduled = scheduled;
  }
}

void WindowRuntime::begin_frame_scheduling() {
  set_root_redraw_scheduled(true);
  state_->scheduling.invalidation_state_ = {};
  state_->scheduling.deferred_redraw_request_ = false;
  state_->scheduling.rendering_frame_ = true;
  state_->scheduling.next_frame_redraw_requested_ = false;
}

void WindowRuntime::complete_frame_scheduling() {
  auto& scheduling = state_->scheduling;
  const bool request_next_frame = scheduling.next_frame_redraw_requested_;
  abort_frame_scheduling();
  if (!request_next_frame || !state_->windows.window_ || state_->core.should_quit_ ||
      state_->core.shutting_down_) return;
  // With inline redraw, yield after one follow-up. Keep the next request
  // out of ordinary deferred flushes (including close notification).
  if (scheduling.dispatching_followup_) {
    scheduling.redraw_scheduled_ = true;
    set_root_redraw_scheduled(true);
    scheduling.next_frame_redraw_requested_ = true;
    request_platform_wakeup();
    return;
  }
  struct Reset { bool& active; ~Reset() { active = false; } } reset{scheduling.dispatching_followup_};
  scheduling.dispatching_followup_ = true;
  schedule_redraw();
}

void WindowRuntime::abort_frame_scheduling() {
  state_->scheduling.rendering_frame_ = false;
  state_->scheduling.redraw_scheduled_ = false;
  state_->scheduling.deferred_redraw_request_ = false;
  state_->scheduling.next_frame_redraw_requested_ = false;
  set_root_redraw_scheduled(false);
}

} // namespace cgpui
