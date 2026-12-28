#include "view_internal.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::scene3d {
namespace {

bool cancel_gesture(const PlatformEvent& event) {
  if (const auto* key = std::get_if<KeyboardKey>(&event))
    return key->action == KeyAction::pressed && key->key_code == 27;
  if (const auto* focus = std::get_if<WindowFocused>(&event)) return !focus->focused;
  if (const auto* capture = std::get_if<PointerCaptureChanged>(&event)) return !capture->captured;
  if (const auto* activation = std::get_if<WindowActivated>(&event)) return !activation->active;
  return false;
}

} // namespace

EventResult SceneView::handle_event(const PlatformEvent& event, const WindowRuntimeContext& cx) {
  auto& s = *state_;
  const bool owns_keys = s.element.value && cx.input.keyboard_focus_element_owner == s.element;
  if (!owns_keys || !cx.input.focused) s.preedit = false;
  if (const auto* focus = std::get_if<WindowFocused>(&event); focus && !focus->focused) s.preedit = false;
  if (const auto* ime = std::get_if<ImeComposition>(&event)) {
    s.preedit = owns_keys && cx.input.focused && ime->phase == ImeCompositionPhase::update && !ime->text.empty();
    return EventResult::unhandled();
  }
  const auto* button = std::get_if<PointerButton>(&event);
  const bool left = button && button->button == MouseButton::left;
  if (s.drag) {
    const auto* move = std::get_if<PointerMoved>(&event);
    const bool finish = left && !button->pressed;
    const bool cancel = s.drag->retired || cancel_gesture(event);
    if (!move && !finish && !cancel) return EventResult::unhandled();
    if (cancel) {
      if (!s.drag->retired) s.update_camera(s.drag->saved, s.aspect);
    } else {
      const Point at = move ? move->position : button->position;
      const float dx = at.x - s.drag->start.x, dy = at.y - s.drag->start.y;
      if (std::hypot(dx, dy) >= 3) s.drag->moved = true;
      if (s.drag->moved) {
        auto next = s.drag->saved;
        next.yaw -= dx * 0.008F;
        next.pitch += dy * 0.008F;
        s.update_camera(next, s.aspect);
      } else if (finish) s.selected_index = s.pick_index(at);
    }
    if (cancel || finish) {
      const auto owner = s.drag->owner;
      s.drag.reset();
      cx.release_pointer(owner);
    }
  } else {
    if (!s.pass || !s.element.value || s.bounds.size.width <= 0) return EventResult::unhandled();
    // Let a menu or other hit-testable overlay intercept input on the view.
    const auto inside = [&](Point at) {
      return contains(s.bounds, at) && (!cx.event_route || !cx.event_route->target_element_id ||
                                       cx.event_route->target_element_id == s.element);
    };
    if (left && button->pressed && inside(button->position)) {
      cx.request_keyboard_focus(s.element);
      if (button->click_count >= 2) reset();
      else {
        s.drag = State::Drag{s.element, button->position, s.camera};
        cx.capture_pointer(s.element);
      }
    } else if (const auto* wheel = std::get_if<PointerScrolled>(&event)) {
      if (!inside(wheel->position) || !std::isfinite(wheel->delta.y) || !wheel->delta.y)
        return EventResult::unhandled();
      auto next = s.camera;
      const auto delta = wheel->delta.y / (wheel->precise ? 180.0F : 4.0F);
      next.distance *= std::exp2(-std::clamp(delta, -4.0F, 4.0F));
      if (!set_camera(next)) return EventResult::unhandled();
    } else {
      const auto* key = std::get_if<KeyboardKey>(&event);
      // Esc already ended our orbit and released capture. The runtime
      // tracks the held button until mouse-up, including its original
      // element. Other elements' gestures must still block shortcuts.
      const bool other_drag = cx.input.dragging && cx.input.dragging_element_id != s.element;
      if (!key || !owns_keys || s.preedit || cx.input.pointer_captured || other_drag ||
          !s.keyboard(*key, cx.input.focused)) return EventResult::unhandled();
    }
  }
  cx.request_render();
  return EventResult::consumed_event();
}

} // namespace cgpui::scene3d
