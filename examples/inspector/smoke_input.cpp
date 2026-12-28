#include "session.hpp"

#include "cgpui/prelude.hpp"

namespace inspector {
using namespace cgpui;

bool Session::verify_input_trace(WindowRuntime& runtime) {
  const auto frame = observer->latest(other);
  if (!frame || frame != ticket.frame() || frame->nodes.size() != 3) return false;
  const auto& slider = frame->nodes[2];
  if (!slider.element_id || !slider.bounds || slider.role != AccessibilityRole::slider) return false;
  const auto id = *slider.element_id;
  const auto held = PointerCaptureOwner::element(id);
  const auto [origin, size] = *slider.bounds;
  const Point point{origin.x + size.width * .75f, origin.y + size.height / 2};
  Window(runtime, other).with_context([&](const ViewContext& cx) {
    const auto test = cx.test_context();
    test.dispatch_pointer_move(point);
    test.dispatch_pointer_button(MouseButton::left, true, point);
    test.dispatch_pointer_button(MouseButton::left, false, point);
  });

  // X11 can acknowledge capture synchronously before the button handler returns.
  int transitions = 0, buttons = 0;
  const auto& rows = timeline.entries();
  for (auto it = rows.rbegin(); it != rows.rend(); ++it) {
    if (it->window != other) continue;
    if (const auto* event = std::get_if<Dispatch>(&it->detail);
        event && event->kind == EventKind::pointer_button) {
      if (event->target != id || !event->consumed || event->cancelled || event->truncated ||
          event->invalidation != DispatchInvalidation::render ||
          event->steps.value_or(0) < 2 || it - rows.rbegin() < std::ptrdiff_t(*event->steps)) return false;
      const auto* first = std::get_if<HandlerReturn>(&(it - std::ptrdiff_t(*event->steps))->detail);
      const auto* last = std::get_if<HandlerReturn>(&(it - 1)->detail);
      if (!first || first->dispatch_sequence != it->sequence || first->step.stage != DispatchStage::target ||
          first->step.element != id || first->step.result.consumed || !last || last->dispatch_sequence != it->sequence ||
          last->step.stage != DispatchStage::view || !last->step.result.consumed ||
          last->step.view != ViewId{event->view} || last->step.invalidation != DispatchInvalidation::render ||
          !first->step.elapsed_ns || !last->step.elapsed_ns) return false;
      ++buttons;
    }
    const auto* change = std::get_if<InputChange>(&it->detail);
    if (!change || change->before.capture == change->after.capture) continue;
    if (it == rows.rbegin() || change->after.focus != id) return false;
    const auto& source = *(it - 1);
    if (source.window != other || source.sequence != change->observed_at) return false;
    if (const auto* event = std::get_if<Dispatch>(&source.detail)) {
      if (event->kind != EventKind::pointer_button && event->kind != EventKind::pointer_capture_changed)
        return false;
    } else if (!std::holds_alternative<Presented>(source.detail)) return false;
    if (transitions == 0 && !change->before.capture && change->after.capture == held) ++transitions;
    else if (transitions == 1 && change->before.capture == held && !change->after.capture) ++transitions;
    else return false;
  }
  return transitions == 2 && buttons == 2;
}

} // namespace inspector
