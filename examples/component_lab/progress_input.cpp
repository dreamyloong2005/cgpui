#include "progress.hpp"

#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>
#include <cmath>
#include <variant>

namespace lab {
using namespace cgpui;

EventResult Progress::handle_event(const PlatformEvent& event, const ViewContext& context) {
  if (paused_) return EventResult::unhandled();
  if (number_id_.value && edit_number(event, context).consumed)
    return EventResult::consumed_event();
  if (!slider_id_.value || track_.size.width <= 0) return EventResult::unhandled();
  const auto change = [&](float x) {
    if (!std::isfinite(x)) return EventResult::unhandled();
    const float t = std::clamp((x - track_.origin.x) / track_.size.width, 0.f, 1.f);
    set_percent(static_cast<int>(std::lround(t * 100)));
    context.request_render();
    return EventResult::consumed_event();
  };
  const auto* capture = std::get_if<PointerCaptureChanged>(&event);
  const auto* focus = std::get_if<WindowFocused>(&event);
  if (dragging_ && ((capture && !capture->captured) || (focus && !focus->focused))) {
    dragging_ = false;
    context.release_pointer(slider_id_);
  }
  if (const auto* button = std::get_if<PointerButton>(&event);
      button && button->button == MouseButton::left) {
    if (button->pressed && contains(track_, button->position)) {
      dragging_ = true;
      context.request_keyboard_focus(slider_id_);
      context.capture_pointer(slider_id_);
      return change(button->position.x);
    }
    if (!button->pressed && dragging_) {
      dragging_ = false;
      context.release_pointer(slider_id_);
      return change(button->position.x);
    }
  }
  if (const auto* move = std::get_if<PointerMoved>(&event); move && dragging_) {
    return change(move->position.x);
  }
  const auto* key = std::get_if<KeyboardKey>(&event);
  if (!key || key->action != KeyAction::pressed ||
      context.input_state().keyboard_focus_element_owner != slider_id_) {
    return EventResult::unhandled();
  }
  switch (key->key_code) {
    case 36: set_percent(0); break; // Home
    case 35: set_percent(100); break; // End
    case 37: set_percent(percent_ - key_step()); break;
    case 39: set_percent(percent_ + key_step()); break;
    default: return EventResult::unhandled();
  }
  context.request_render();
  return EventResult::consumed_event();
}
} // namespace lab
