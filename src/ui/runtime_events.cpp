#include "ui_internal.hpp"
#include "observation/async_scope_internal.hpp"
#include "runtime_window_lifetime_internal.hpp"
#include "runtime_route_scope_internal.hpp"
#include "observation/dispatch_internal.hpp"

#include "runtime_popups_internal.hpp"

namespace cgpui {

void WindowRuntime::handle_event(const PlatformEvent& event) {
  detail::CallbackPause pause(state_->diagnostics);
  detail::DispatchScope trace(state_->diagnostics.dispatch_, state_->diagnostics.observation_,
                              state_->windows.root_window_runtime_id_);
  const RuntimeWindowCallbackScope scope(*this, !std::holds_alternative<WindowWakeupRequested>(event));
  if (RuntimePopups::forward_keyboard(*this, event)) {
    return;
  }
  const ActionWindowScope actions{state_->actions.action_window_runtime_id_, state_->windows.root_window_runtime_id_};
  if (handle_accessibility_action_event(event, state_->views.root_view_id_)) {
    return;
  }
  if (handle_native_menu_command_event(event, state_->views.root_view_id_)) {
    return;
  }
  if (handle_window_control_event(event)) {
    return;
  }

  if (state_->windows.window_ == nullptr || state_->windows.renderer_ == nullptr) {
    return;
  }

  update_input_state_for_event(event);
  RuntimeRouteScope route(state_->input.current_event_route_, state_->input.dispatching_view_event_);
  state_->input.current_event_route_ = EventRouter::route_to_root(event, state_->views.root_view_id_);
  const std::optional<ElementId> hit_element_id =
      hit_test_target_for_event(event);
  update_hover_cursor_for_event(event, hit_element_id);
  resolve_event_route_target(event, hit_element_id);
  refresh_route_ancestry(*state_->input.current_event_route_);
  update_active_state_for_event(event);
  refresh_disabled_interaction_state();
  apply_focus_activation_for_event(event);
  bool consumed = false;
  apply_keyboard_bindings_for_event(event, consumed);
  apply_text_input_for_event(event);
  const EventResult result = consumed ? EventResult::consumed_event() : dispatch_current_event_route(event);
  route.routed();
  finish_event_dispatch(result);
}

} // namespace cgpui
