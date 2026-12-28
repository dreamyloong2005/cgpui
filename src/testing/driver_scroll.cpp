#include "cgpui/testing/driver.hpp"

#include <cmath>

namespace cgpui::testing {
namespace {

bool within(const FrameSample& frame, std::size_t index, std::size_t ancestor) {
  // Collector parents precede children. The index is never valid in another frame.
  while (index > ancestor) {
    const auto parent = frame.nodes[index].parent;
    if (!parent || *parent >= index) return false;
    index = *parent;
  }
  return index == ancestor;
}

std::optional<Point> center(const NodeSample& node, Size window) {
  if (!node.bounds) return {};
  const auto& rect = *node.bounds;
  const Point p{rect.origin.x + rect.size.width / 2, rect.origin.y + rect.size.height / 2};
  if (!std::isfinite(p.x) || !std::isfinite(p.y) || !contains(rect, p) ||
      !contains(Rect{{}, window}, p)) return {};
  return p;
}

std::optional<std::size_t> index_of(const FrameSample& frame, ElementId id) {
  for (std::size_t i = 0; i < frame.nodes.size(); ++i)
    if (frame.nodes[i].element_id == id) return i;
  return {};
}

Step check_row(const FrameObserver& observer, const TestAppWindow& window,
               const FrameSample& frame, std::size_t port, const Locator& target) {
  std::optional<std::size_t> row;
  for (auto handle : locate(frame, target).candidates) {
    if (handle.index == port || !within(frame, handle.index, port)) continue;
    if (row) return Step::ambiguous;
    row = handle.index;
  }
  if (!row) return Step::missing;
  const auto& node = frame.nodes[*row];
  const auto p = center(node, frame.viewport);
  // Virtualized widgets can publish overscan rows outside their own bounds
  // even when those rows are still inside the window.
  if (!p || !contains(*frame.nodes[port].bounds, *p)) return Step::missing;
  if (!node.enabled) return Step::disabled;
  const auto hit = observer.hit_test(window, *p);
  const auto index = hit ? index_of(frame, *hit) : std::nullopt;
  // Some rows are semantic children; the enclosing widget handles input.
  if (!index || !within(frame, *index, port) ||
      (!within(frame, *row, *index) && !within(frame, *index, *row))) return Step::occluded;
  return Step::ok;
}

} // namespace

Step Driver::scroll_to(const Locator& viewport, const Locator& target,
                       Point wheel_delta, std::size_t max_scrolls) const {
  if (!std::isfinite(wheel_delta.x) || !std::isfinite(wheel_delta.y) ||
      (wheel_delta.x == 0 && wheel_delta.y == 0)) return Step::not_routable;
  if (!target.role && !target.name && target.key_path.empty()) return Step::missing;
  for (;;) {
    if (auto step = refresh(); step != Step::ok) return step;
    const auto frame = observer_.latest(window_);
    const auto selection = locate(*frame, viewport);
    if (selection.match == Match::missing) return Step::missing;
    if (selection.match == Match::ambiguous) return Step::ambiguous;
    const auto port = selection.unique()->index;
    const auto& node = frame->nodes[port];
    if (!node.enabled) return Step::disabled;
    if (!node.element_id) return Step::not_routable;
    const auto point = center(node, frame->viewport);
    if (!point) return Step::not_visible;
    const auto row = check_row(observer_, window_, *frame, port, target);
    if (row != Step::missing) return row;
    if (!max_scrolls) return Step::timeout;
    const auto hit = observer_.hit_test(window_, *point);
    const auto index = hit ? index_of(*frame, *hit) : std::nullopt;
    const auto capture = window_.input_state().pointer_capture_owner;
    if (!index || !within(*frame, *index, port) ||
        (capture && *capture != PointerCaptureOwner::element(*hit))) return Step::occluded;
    if (!frame->nodes[*index].enabled) return Step::disabled;
    const auto before = observer_.last_event(window_);
    if (!window_.dispatch_platform_event(PointerScrolled{wheel_delta, *point}) ||
        !window_.active()) return Step::closed;
    const auto event = observer_.last_event(window_);
    if (!event || (before && event->sequence <= before->sequence) ||
        event->event_kind != EventKind::pointer_scrolled ||
        event->route.target_element_id != hit) return Step::unavailable;
    if (event->result.cancelled) return Step::cancelled;
    if (!event->result.consumed) return Step::unhandled;
    --max_scrolls;
  }
}

} // namespace cgpui::testing
