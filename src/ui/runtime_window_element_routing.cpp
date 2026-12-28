#include "ui_internal.hpp"
#include "runtime_gesture_synthesis.hpp"
#include "runtime_focus_order_internal.hpp"
#include "element_tree_owned_dispatch_internal.hpp"
#include "observation/dispatch_call_internal.hpp"

namespace cgpui {
namespace {

[[nodiscard]] std::vector<ElementId> tree_ancestry(
    const ElementTree& tree,
    ElementId element_id) {
  std::vector<ElementId> ancestry;
  std::optional<ElementId> current = element_id;
  while (current.has_value() && current->value != 0 &&
         tree.get(*current) != nullptr) {
    ancestry.push_back(*current);
    current = tree.parent(*current);
  }
  return ancestry;
}

} // namespace

// Hit test, cursor, target (focus owner for keys, capture owner while
// captured, else the hit element), focus on a left press, then the element
// ancestry; the view gets the event unless an element consumed it.
EventResult WindowRuntime::dispatch_record_event_through_elements(
    WindowRuntimeRecord& record,
    View& view,
    const PlatformEvent& event) {
  const auto hit = update_record_hover_cursor(record, event);
  if (!record.active) return EventResult::consumed_event();
  if (static_tree_for_record(record) != nullptr) {
    return dispatch_record_event_through_static_elements(record, view, event);
  }
  ElementTree* tree = element_tree_for_record(record);
  if (const auto* key = std::get_if<KeyboardKey>(&event); tree && key && is_focus_traversal_key(*key)) {
    const auto id = focus_detail::next(focus_detail::ordered_ids(*tree),
                                       record.input.keyboard_focus_element_owner, key->modifiers.shift);
    if (id) {
      request_keyboard_focus_for_window(record.runtime_id, *id);
      tree->get(*id)->focus(ElementFocusContext{.element_id = *id});
      if (!record.active) return EventResult::consumed_event();
      tree = element_tree_for_record(record);
    }
  }
  const std::optional<Point> position = pointer_position_for(event);
  if (tree != nullptr && record.event_route.has_value()) {
    EventRoute& route = *record.event_route;
    if (record.input.keyboard_focus_element_owner.has_value() &&
        is_keyboard_routed_event(event)) {
      route.target_element_id = record.input.keyboard_focus_element_owner;
    } else if (record.input.pointer_capture_owner.has_value() &&
               position.has_value()) {
      apply_pointer_capture_owner_to_route(
          *record.input.pointer_capture_owner, route);
    } else if (hit.has_value()) {
      route.target_element_id = hit;
    }
    route.element_ancestry.clear();
    if (route.target_element_id.has_value()) {
      route.element_ancestry = tree_ancestry(*tree, *route.target_element_id);
    }
    if (is_focus_activation_event(event) && route.target_element_id.has_value()) {
      Element* target = tree->get(*route.target_element_id);
      if (target != nullptr && target->enabled() && target->focusable()) {
        request_keyboard_focus_for_window(record.runtime_id, *route.target_element_id);
        target->focus(ElementFocusContext{.element_id = *route.target_element_id});
        if (!record.active) return EventResult::consumed_event();
      }
    }
    const auto* target = route.target_element_id ? tree->get(*route.target_element_id) : nullptr;
    const auto enabled_target = target && target->enabled() ? route.target_element_id : std::nullopt;
    synthesize_pointer_gesture_state(record.input, event, enabled_target);
    if (dispatch_record_text(record, event)) return EventResult::consumed_event();
    // dispatch_action runs in this window (action_window_runtime_id_).
    const flex_detail::OwnedRouteDispatch scope(tree, route.target_element_id.value_or(ElementId{}));
    const ElementEventContext element_context{
        .target_element_id = route.target_element_id.value_or(ElementId{}),
        .dispatch_action =
            [this](std::string_view action_name) {
              return dispatch_action(std::string(action_name)).result;
            },
    };
    if (auto* trace = state_->diagnostics.dispatch_) trace->expect_elements(route.element_ancestry.size());
    for (const ElementId element_id : route.element_ancestry) {
      Element* element = tree->get(element_id);
      if (element == nullptr || !element->enabled()) continue;
      const EventResult result = detail::DispatchCall::element(state_->diagnostics.dispatch_, element_id,
          element_context, [&] { return element->handle_event(event, element_context); });
      if (!record.active) return result;
      if (result.consumed || result.cancelled) return result;
    }
    // Clicks and keyboard activation, as in the root window.
    if (should_dispatch_synthesized_click_event(record.input, event, route) ||
        should_dispatch_synthesized_keyboard_activation_event(event, route)) {
      const EventResult result = dispatch_synthesized_click_event(
          event, route, element_context, state_->diagnostics.dispatch_,
          [tree](ElementId element_id) { return tree->get(element_id); });
      if (!record.active) return result;
      if (result.consumed || result.cancelled) return result;
    }
  }
  return detail::DispatchCall::view(state_->diagnostics.dispatch_, record.root_view_id,
      [&] { return view.handle_event(event, context_for_record(record)); });
}

} // namespace cgpui
