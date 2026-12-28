#include "ui_internal.hpp"
#include "observation/async_scope_internal.hpp"
#include "observation/dispatch_internal.hpp"

namespace cgpui {

void WindowRuntime::request_render() {
  if (auto* trace = state_->diagnostics.dispatch_)
    trace->request(state_->windows.root_window_runtime_id_, DispatchInvalidation::render);
  if (auto* async = state_->diagnostics.async_; async && state_->windows.window_ && !state_->core.should_quit_)
    async->request(state_->windows.root_window_runtime_id_, DispatchInvalidation::render);
  state_->scheduling.invalidation_state_.render = true;
  state_->scheduling.invalidation_state_.layout = true;
  state_->scheduling.invalidation_state_.paint = true;
  notify_window_observers();
  notify_view_observers(state_->views.root_view_id_);
  schedule_redraw();
}

void WindowRuntime::request_layout() {
  if (auto* trace = state_->diagnostics.dispatch_)
    trace->request(state_->windows.root_window_runtime_id_, DispatchInvalidation::layout);
  if (auto* async = state_->diagnostics.async_; async && state_->windows.window_ && !state_->core.should_quit_)
    async->request(state_->windows.root_window_runtime_id_, DispatchInvalidation::layout);
  state_->scheduling.invalidation_state_.layout = true;
  state_->scheduling.invalidation_state_.paint = true;
  notify_window_observers();
  notify_view_observers(state_->views.root_view_id_);
  schedule_redraw();
}

void WindowRuntime::request_paint() {
  if (auto* trace = state_->diagnostics.dispatch_)
    trace->request(state_->windows.root_window_runtime_id_, DispatchInvalidation::paint);
  if (auto* async = state_->diagnostics.async_; async && state_->windows.window_ && !state_->core.should_quit_)
    async->request(state_->windows.root_window_runtime_id_, DispatchInvalidation::paint);
  state_->scheduling.invalidation_state_.paint = true;
  notify_window_observers();
  notify_view_observers(state_->views.root_view_id_);
  schedule_redraw();
}

void WindowRuntime::clear_invalidation() {
  state_->scheduling.invalidation_state_ = {};
  state_->scheduling.redraw_scheduled_ = false;
  set_root_redraw_scheduled(false);
  state_->scheduling.deferred_redraw_request_ = false;
  state_->scheduling.next_frame_redraw_requested_ = false;
}

InvalidationState WindowRuntime::invalidation_state() const {
  return state_->scheduling.invalidation_state_;
}

} // namespace cgpui
