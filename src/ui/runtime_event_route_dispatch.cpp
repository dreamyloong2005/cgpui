#include "ui_internal.hpp"
#include "runtime_gesture_synthesis.hpp"
#include "element_tree_owned_dispatch_internal.hpp"
#include "observation/dispatch_call_internal.hpp"

namespace cgpui {

std::optional<ViewId> WindowRuntime::action_dispatch_view_id() const {
  if (state_->input.current_event_route_.has_value()) {
    return state_->input.current_event_route_->target_view_id;
  }
  return state_->views.root_view_id_;
}

ScrollState* WindowRuntime::scroll_state_for_route(const EventRoute& route) {
  if (!route.target_element_id.has_value()) {
    return nullptr;
  }

  const std::span<const ElementId> ancestry(route.element_ancestry);
  const auto route_ids =
      ancestry.empty()
          ? std::span<const ElementId>(&*route.target_element_id, 1)
          : ancestry;
  for (ElementId element_id : route_ids) {
    auto* node = routed_element(element_id);
    if (!node || !node->enabled()) continue;
    ScrollState* state;
    if (auto* scroll = dynamic_cast<ScrollElement*>(node)) state = scroll->state();
    else if (auto* list = dynamic_cast<ScrollableListElement*>(node)) state = list->state();
    else continue;
    if (auto* trace = state_->diagnostics.dispatch_; state && trace)
      trace->append({DispatchStage::scroll, element_id, {}, {}, EventResult::consumed_event()});
    return state;
  }

  return nullptr;
}

EventResult WindowRuntime::dispatch_routed_element_event(
    const PlatformEvent& event,
    const EventRoute& route) {
  if (!route.target_element_id.has_value()) {
    return EventResult::unhandled();
  }

  const flex_detail::OwnedRouteDispatch scope(
      state_->elements.owned_element_tree_.get(), *route.target_element_id);
  const ElementEventContext context{
      .target_element_id = *route.target_element_id,
      .dispatch_action =
          [this](std::string_view action_name) {
            const ActionDispatchResult dispatch =
                dispatch_action(std::string(action_name));
            return dispatch.result;
          },
  };
  const std::span<const ElementId> ancestry(route.element_ancestry);
  const auto route_ids =
      ancestry.empty()
          ? std::span<const ElementId>(&*route.target_element_id, 1)
          : ancestry;
  if (auto* trace = state_->diagnostics.dispatch_) trace->expect_elements(route_ids.size());
  for (ElementId element_id : route_ids) {
    Element* element = routed_element(element_id);
    if (element == nullptr || !element->enabled()) {
      continue;
    }

    const EventResult result = detail::DispatchCall::element(state_->diagnostics.dispatch_, element_id,
        context, [&] { return element->handle_event(event, context); });
    if (result.consumed || result.cancelled) {
      return result;
    }
  }

  if (should_dispatch_synthesized_click_event(state_->input.input_, event, route) ||
      should_dispatch_synthesized_keyboard_activation_event(event, route)) {
    return dispatch_synthesized_click_event(
        event, route, context, state_->diagnostics.dispatch_,
        [this](ElementId element_id) {
          return routed_element(element_id);
        });
  }

  return EventResult::unhandled();
}

} // namespace cgpui
