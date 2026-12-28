#include "ui_internal.hpp"
#include "observation/async_scope_internal.hpp"
#include "runtime_window_scale_diagnostics_internal.hpp"
#include "runtime_window_lifetime_internal.hpp"
#include "runtime_route_scope_internal.hpp"
#include "observation/dispatch_internal.hpp"
#include "runtime_surface_extent_internal.hpp"
namespace cgpui {

void WindowRuntime::dispatch_view_event_for_record(
    WindowRuntimeRecord& record,
    View& view,
    const PlatformEvent& event) {
  if (!record.active || record.window == nullptr || record.renderer == nullptr) {
    return;
  }

  update_input_state_for_record(record, event);
  RuntimeRouteScope route(record.event_route, state_->input.dispatching_view_event_);
  begin_event_route_for_record(record, event);
  const EventResult result = dispatch_record_event_through_elements(record, view, event);
  route.routed();
  finish_event_dispatch_for_record(record, result);
}

void WindowRuntime::handle_native_additional_window_event(
    WindowRuntimeId runtime_id,
    const PlatformEvent& event) {
  // The platform may broadcast a wake to every native window. Only the root
  // pumps the scheduler; a child must not route it as input or trigger diagnostics.
  if (std::holds_alternative<WindowWakeupRequested>(event)) return;
  WindowRuntimeRecord* record = find_window_runtime_record(runtime_id);
  if (record == nullptr || !record->active) return;
  detail::CallbackPause pause(state_->diagnostics);
  detail::DispatchScope trace(state_->diagnostics.dispatch_, state_->diagnostics.observation_, runtime_id);
  const RuntimeWindowCallbackScope callback_scope(*this);
  // Actions fired while this event is handled run in this window.
  const ActionWindowScope action_window{state_->actions.action_window_runtime_id_, runtime_id};
  if (handle_accessibility_action_event(event, record->root_view_id, record)) {
    return;
  }
  if (handle_native_menu_command_event(event, record->root_view_id)) {
    return;
  }
  if (std::holds_alternative<WindowCloseRequested>(event)) {
    close_window_record_after_event(*record, event);
    return;
  }
  View* view = find_view(record->root_view_id);
  if (view == nullptr) return;
  if (const auto* resized = std::get_if<WindowResized>(&event)) {
    if (auto sink = state_->diagnostics.observation_.lock()) sink->resize(runtime_id);
    const bool restoring = runtime_surface_suspended(record->framebuffer_size, record->scale);
    if (restoring) record->redraw_scheduled = false;
    record->framebuffer_size = resized->size;
    record->viewport_size = to_logical_pixels(resized->size, resized->scale);
    record->scale = resized->scale;
    record->descriptor.size = to_logical_pixels(resized->size, resized->scale);
    const Result<void> resize_result =
        state_->windows.surface_resizes_.request(record->runtime_id,
            *record->renderer, resized->size, resized->scale);
    record_platform_diagnostic(
        window_scale_diagnostic(*resized, resize_result.has_value()));
    if (runtime_surface_suspended(resized->size, resized->scale))
      state_->scheduling.frame_readiness_.clear(*this, runtime_id);
    else if (restoring && resize_result && !runtime_surface_suspended(record->framebuffer_size, record->scale))
      request_render_for_window(runtime_id);
    if (!resize_result && !state_->scheduling.frame_readiness_.handle(
            *this, runtime_id, resize_result.error())) fail_and_quit(resize_result.error());
    return;
  }
  if (std::holds_alternative<WindowRedrawRequested>(event)) {
    record->redraw_scheduled = true;
    handle_redraw_for_record(*record, *view);
    return;
  }
  if (std::holds_alternative<WindowActivated>(event) ||
      std::holds_alternative<WindowMinimized>(event) ||
      std::holds_alternative<WindowRestored>(event)) {
    if (const auto* activated = std::get_if<WindowActivated>(&event);
        activated != nullptr) {
      record->input.focused = activated->active;
    } else if (const auto* minimized = std::get_if<WindowMinimized>(&event);
               minimized != nullptr) {
      record->input.focused = !minimized->minimized;
    } else {
      record->input.focused = false;
    }
    record_lifecycle_event_for_record(*record, event);
    return;
  }

  if (std::holds_alternative<WindowMoved>(event)) {
    record_lifecycle_event_for_record(*record, event);
    return;
  }
  dispatch_view_event_for_record(*record, *view, event);
}

} // namespace cgpui
