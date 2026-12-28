#include "ui_internal.hpp"
#include "observation/async_scope_internal.hpp"

namespace cgpui {

void WindowRuntime::defer(DeferredCallback callback) {
  if (!callback || state_->core.shutting_down_) {
    return;
  }
  state_->scheduling.deferred_callbacks_.push_back(std::move(callback));
  request_platform_wakeup();
}

void WindowRuntime::batch_updates(UpdateBatchCallback callback) {
  if (!callback || state_->core.should_quit_) {
    return;
  }

  state_->scheduling.update_batch_depth_ += 1;
  callback(context());
  state_->scheduling.update_batch_depth_ -= 1;
  if (state_->scheduling.update_batch_depth_ == 0) {
    flush_deferred_redraw_request();
  }
}

void WindowRuntime::schedule_redraw() {
  if (state_->windows.window_ == nullptr || state_->core.should_quit_) {
    return;
  }
  if (state_->scheduling.rendering_frame_) {
    state_->scheduling.next_frame_redraw_requested_ = true;
    return;
  }
  if (state_->scheduling.redraw_scheduled_) {
    return;
  }
  state_->scheduling.redraw_scheduled_ = true;
  set_root_redraw_scheduled(true);
  if (state_->input.dispatching_view_event_ || state_->scheduling.draining_deferred_callbacks_ || state_->scheduling.firing_timers_ ||
      state_->tasks.draining_task_completions_ || state_->scheduling.handling_wakeup_ || state_->scheduling.update_batch_depth_ > 0) {
    state_->scheduling.deferred_redraw_request_ = true;
    return;
  }
  state_->windows.window_->request_redraw();
}

void WindowRuntime::flush_deferred_redraw_request() {
  if (!state_->scheduling.deferred_redraw_request_ || state_->scheduling.handling_wakeup_ || state_->windows.window_ == nullptr ||
      state_->core.should_quit_) {
    return;
  }
  state_->scheduling.deferred_redraw_request_ = false;
  state_->windows.window_->request_redraw();
}

void WindowRuntime::request_platform_wakeup() {
  if (state_->windows.window_ == nullptr || state_->core.should_quit_) {
    return;
  }
  state_->core.application_.request_wakeup();
}

void WindowRuntime::handle_wakeup() {
  collect_retired_native_windows();
  if (state_->windows.window_ == nullptr || state_->windows.renderer_ == nullptr || state_->core.should_quit_) {
    return;
  }
  state_->scheduling.handling_wakeup_ = true;
  sync_platform_time();
  drain_async_io_completions();
  drain_task_completions();
  drain_cross_thread_entity_operations();
  fire_due_timers();
  drain_deferred_callbacks();
  state_->scheduling.dispatch_child_redraws(*this);
  state_->scheduling.handling_wakeup_ = false;
  // Only a wake can release a yielded follow-up. An intervening native
  // paint or clear_invalidation() will already have consumed it.
  auto& scheduling = state_->scheduling;
  if (scheduling.next_frame_redraw_requested_ && !scheduling.rendering_frame_ &&
      !scheduling.dispatching_followup_) {
    scheduling.next_frame_redraw_requested_ = false;
    scheduling.deferred_redraw_request_ = true;
  }
  flush_deferred_redraw_request();
}

void WindowRuntime::drain_deferred_callbacks() {
  while (!state_->scheduling.deferred_callbacks_.empty() && !state_->core.should_quit_) {
    std::vector<DeferredCallback> callbacks;
    callbacks.swap(state_->scheduling.deferred_callbacks_);
    state_->scheduling.draining_deferred_callbacks_ = true;
    for (DeferredCallback& callback : callbacks) {
      if (callback) {
        detail::AsyncScope source(state_->diagnostics, AsyncOrigin::deferred);
        callback(context());
      }
    }
    state_->scheduling.draining_deferred_callbacks_ = false;
  }
}

} // namespace cgpui
