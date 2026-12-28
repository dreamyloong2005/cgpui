#include "ui_internal.hpp"
#include "runtime_route_scope_internal.hpp"

namespace cgpui {

bool WindowRuntime::handle_native_menu_command_event(
    const PlatformEvent& event,
    ViewId target_view_id) {
  const auto* command = std::get_if<NativeMenuCommand>(&event);
  if (command == nullptr) return false;
  const auto id = state_->actions.action_window_runtime_id_;
  auto* record = id && *id != state_->windows.root_window_runtime_id_
      ? find_window_runtime_record(*id) : nullptr;
  auto& slot = record ? record->event_route : state_->input.current_event_route_;
  RuntimeRouteScope route(slot, state_->input.dispatching_view_event_);
  slot = EventRouter::route_to_root(event, target_view_id);
  refresh_route_ancestry(*slot);
  const ActionDispatchResult dispatch = dispatch_action(command->action_name);
  record_platform_diagnostic(PlatformDiagnosticEvent{
      .kind = PlatformDiagnosticKind::menu,
      .event_kind = EventKind::native_menu_command,
      .operation = command->source == NativeMenuCommandSource::accelerator
          ? "dispatch-native-menu-accelerator"
          : "dispatch-native-menu-command",
      .supported = true,
      .succeeded = dispatch.handled,
      .value_count = command->command_id,
  });
  route.routed();
  if (record) finish_event_dispatch_for_record(*record, dispatch.result);
  else finish_event_dispatch(dispatch.result);
  return true;
}

} // namespace cgpui
