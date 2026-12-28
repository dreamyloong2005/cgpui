#include "ui_internal.hpp"
#include "observation/async_scope_internal.hpp"
#include "runtime_window_lifetime_internal.hpp"
#include "observation/dispatch_internal.hpp"

namespace cgpui {

void WindowRuntime::request_render_for_window(WindowRuntimeId runtime_id) {
  if (runtime_id == state_->windows.root_window_runtime_id_) {
    request_render();
    return;
  }
  RuntimeScheduleState::schedule_child_redraw(*this, runtime_id, DispatchInvalidation::render);
}

void WindowRuntime::request_layout_for_window(WindowRuntimeId runtime_id) {
  if (runtime_id == state_->windows.root_window_runtime_id_) {
    request_layout();
    return;
  }
  RuntimeScheduleState::schedule_child_redraw(*this, runtime_id, DispatchInvalidation::layout);
}

void WindowRuntime::request_paint_for_window(WindowRuntimeId runtime_id) {
  if (runtime_id == state_->windows.root_window_runtime_id_) {
    request_paint();
    return;
  }
  RuntimeScheduleState::schedule_child_redraw(*this, runtime_id, DispatchInvalidation::paint);
}

void WindowRuntime::RuntimeScheduleState::schedule_child_redraw(
    WindowRuntime& runtime, WindowRuntimeId runtime_id, DispatchInvalidation kind) {
  auto& state = *runtime.state_;
  if (auto* trace = state.diagnostics.dispatch_) trace->request(runtime_id, kind);
  WindowRuntimeRecord* record = runtime.find_window_runtime_record(runtime_id);
  if (!record || !record->active || !record->window || state.core.should_quit_) return;
  // Record the original intent just once, even if the native redraw is coalesced.
  if (auto* async = state.diagnostics.async_) async->request(runtime_id, kind);
  if (record->redraw_scheduled) return;
  record->redraw_scheduled = true;
  // Ordinary input still flushes at event completion. A frame's own
  // follow-up must not feed the same unbounded deferred callback drain.
  auto& children = state.scheduling.child_redraws_;
  if (children.in_frame()) {
    if (children.enqueue(runtime_id)) runtime.request_platform_wakeup();
    return;
  }
  if (state.windows.window_lifetime_->in_callback()) {
    runtime.defer([runtime_id](const auto& context) {
      if (context.runtime.state_->scheduling.child_redraws_.pending(runtime_id)) return;
      auto* current = context.runtime.find_window_runtime_record(runtime_id);
      if (current != nullptr && current->active && current->window != nullptr && current->redraw_scheduled) {
        current->window->request_redraw();
      }
    });
    return;
  }
  record->window->request_redraw();
}

void WindowRuntime::RuntimeScheduleState::dispatch_child_redraws(WindowRuntime& runtime) {
  if (!child_redraws_.ready()) return;
  for (const auto id : child_redraws_.begin_batch()) {
    if (runtime.state_->core.should_quit_ || runtime.state_->core.shutting_down_) break;
    if (!id.value) continue;
    auto* record = runtime.find_window_runtime_record(id);
    if (record && record->active && record->window && record->redraw_scheduled)
      record->window->request_redraw();
  }
  child_redraws_.end_batch();
}

} // namespace cgpui
