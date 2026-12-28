#include "cgpui/testing/driver.hpp"

#include <cmath>
#include <utility>

namespace cgpui::testing {

Driver::Driver(const FrameObserver& observer, TestAppWindow window)
    : observer_(observer), window_(std::move(window)) {}

Step Driver::refresh() const {
  if (!observer_.observes(window_)) return Step::unavailable;
  if (!window_.active()) return Step::closed;
  const auto old = observer_.latest(window_);
  if (!window_.try_draw_frame()) return Step::frame_failed;
  if (!window_.active()) return Step::closed;
  const auto frame = observer_.latest(window_);
  return frame && frame != old ? Step::ok : Step::unavailable;
}

Step Driver::find(const Locator& locator, std::shared_ptr<const NodeSample>& result) const {
  if (auto step = refresh(); step != Step::ok) return step;
  auto selection = locate(*observer_.latest(window_), locator);
  if (selection.match == Match::missing) return Step::missing;
  if (selection.match == Match::ambiguous) return Step::ambiguous;
  result = observer_.resolve(*selection.unique());
  return result ? Step::ok : Step::unavailable;
}

Step Driver::focus(const Locator& locator) const {
  std::shared_ptr<const NodeSample> node;
  if (auto step = find(locator, node); step != Step::ok) return step;
  if (!node->enabled) return Step::disabled;
  if (!node->element_id || !node->focusable) return Step::not_routable;
  window_.focus(*node->element_id);
  if (auto step = refresh(); step != Step::ok) return step;
  const auto frame = observer_.latest(window_);
  const auto selected = locate(*frame, locator);
  if (selected.match == Match::ambiguous) return Step::ambiguous;
  if (selected.match == Match::missing) return Step::missing;
  return frame->nodes[selected.unique()->index].focused ? Step::ok : Step::not_focused;
}

Step Driver::click(const Locator& locator) const {
  std::shared_ptr<const NodeSample> node;
  if (auto step = find(locator, node); step != Step::ok) return step;
  if (!node->enabled) return Step::disabled;
  if (!node->element_id) return Step::not_routable;
  if (!node->bounds) return Step::not_visible;
  const Rect rect = *node->bounds;
  const Point point{rect.origin.x + rect.size.width / 2, rect.origin.y + rect.size.height / 2};
  if (!(rect.size.width > 0 && rect.size.height > 0) || !std::isfinite(point.x) ||
      !std::isfinite(point.y) || !contains(Rect{{}, window_.viewport_size()}, point)) {
    return Step::not_visible;
  }
  const auto capture = window_.input_state().pointer_capture_owner;
  if ((capture && *capture != PointerCaptureOwner::element(*node->element_id)) ||
      observer_.hit_test(window_, point) != node->element_id) return Step::occluded;
  window_.dispatch_pointer_button(MouseButton::left, true, point);
  if (!window_.active()) return Step::closed;
  window_.dispatch_pointer_button(MouseButton::left, false, point);
  return refresh();
}

Step Driver::press(const Locator& locator, KeyboardKey key) const {
  std::shared_ptr<const NodeSample> node;
  if (auto step = find(locator, node); step != Step::ok) return step;
  if (!node->enabled) return Step::disabled;
  if (!node->element_id) return Step::not_routable;
  if (window_.input_state().keyboard_focus_element_owner != node->element_id) return Step::not_focused;
  window_.dispatch_keystroke(key);
  return refresh();
}

Step Driver::wait_for_value(const Locator& locator, std::string_view value,
                            std::size_t frame_budget) const {
  for (std::size_t i = 0; i < frame_budget; ++i) {
    std::shared_ptr<const NodeSample> node;
    auto step = find(locator, node);
    if (step == Step::missing) continue;
    if (step != Step::ok) return step;
    if (node->value == value) return Step::ok;
  }
  return Step::timeout;
}

} // namespace cgpui::testing
