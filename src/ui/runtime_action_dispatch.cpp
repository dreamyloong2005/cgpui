#include "ui_internal.hpp"
#include "observation/dispatch_call_internal.hpp"

namespace cgpui {

namespace {

bool action_result_stops_bubbling(const EventResult& result) {
  return result.consumed || result.cancelled;
}

} // namespace

ActionDispatchResult WindowRuntime::dispatch_action(std::string name) {
  ActionDispatchResult dispatch{
      .name = std::move(name),
      .result = EventResult::unhandled()};
  const ActionDispatchTarget target = action_dispatch_target();

  const auto try_handler =
      [&](ActionScope scope,
          std::optional<ViewId> view_id,
          std::optional<ElementId> element_id,
          const ActionHandler& handler) {
        if (!action_registration_enabled(dispatch.name, scope, view_id, element_id).value_or(true)) {
          return false;
        }

        const EventResult result = detail::DispatchCall::action(state_->diagnostics.dispatch_,
            state_->actions.action_window_runtime_id_, scope, view_id, element_id,
            [&] { return handler(target.context()); });
        if (!action_result_stops_bubbling(result)) {
          return false;
        }

        dispatch.handled = true;
        dispatch.scope = scope;
        dispatch.view_id = view_id;
        dispatch.element_id = element_id;
        dispatch.result = result;
        state_->diagnostics.last_action_dispatch_ = dispatch;
        return true;
      };

  if (target.focus_owner.has_value()) {
    const auto owner = state_->actions.focused_element_action_handlers_.find(
        target.focus_owner->value);
    if (owner != state_->actions.focused_element_action_handlers_.end()) {
      const auto handler = owner->second.find(dispatch.name);
      if (handler != owner->second.end() &&
          try_handler(
              ActionScope::focused_element,
              std::nullopt,
              target.focus_owner,
              handler->second)) {
        return dispatch;
      }
    }
  }

  if (const std::optional<ViewId> view_id = target.view_id;
      view_id.has_value()) {
    const auto owner = state_->actions.view_action_handlers_.find(view_id->value);
    if (owner != state_->actions.view_action_handlers_.end()) {
      const auto handler = owner->second.find(dispatch.name);
      if (handler != owner->second.end() &&
          try_handler(ActionScope::view, view_id, std::nullopt, handler->second)) {
        return dispatch;
      }
    }
  }

  if (const auto handler = state_->actions.window_action_handlers_.find(dispatch.name);
      handler != state_->actions.window_action_handlers_.end() &&
      try_handler(ActionScope::window, std::nullopt, std::nullopt, handler->second)) {
    return dispatch;
  }

  if (const auto handler = state_->actions.action_handlers_.find(dispatch.name);
      handler != state_->actions.action_handlers_.end()) {
    (void)try_handler(
        ActionScope::app,
        std::nullopt,
        std::nullopt,
        handler->second);
  }

  state_->diagnostics.last_action_dispatch_ = dispatch;
  return dispatch;
}

std::optional<ActionDispatchResult> WindowRuntime::last_action_dispatch()
    const {
  return state_->diagnostics.last_action_dispatch_;
}

} // namespace cgpui
