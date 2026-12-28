#include "cgpui/testing/driver.hpp"

#include <utility>

namespace cgpui::testing {

Step Driver::action(const Locator& locator, AccessibilityActionRequested action) const {
  std::shared_ptr<const NodeSample> node;
  if (auto step = find(locator, node); step != Step::ok) return step;
  if (!node->enabled) return Step::disabled;
  if (!node->element_id) return Step::not_routable;
  action.element_id = node->element_id->value;
  const auto before = observer_.last_event(window_);
  if (!window_.dispatch_platform_event(std::move(action)) || !window_.active()) return Step::closed;
  // Dispatch success only reports delivery to TestApp, not acceptance by the widget.
  const auto event = observer_.last_event(window_);
  if (!event || (before && event->sequence <= before->sequence) ||
      event->event_kind != EventKind::accessibility_action ||
      event->route.target_element_id != node->element_id) return Step::unavailable;
  if (event->result.cancelled) return Step::cancelled;
  if (!event->result.consumed) return Step::unhandled;
  return refresh();
}

} // namespace cgpui
