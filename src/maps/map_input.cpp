#include "map_internal.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cgpui::maps {

void Map::State::bind_owner(const WindowRuntimeContext& cx) {
  const auto next = cx.current_window().runtime_id();
  if (owner == next) return;
  const auto previous = std::exchange(owner, next);
  const auto id = std::exchange(element, {});
  preedit = false;
  // Same-size transfers may reuse the CPU overlay, not its GPU upload.
  pending = true;
  const bool captured = drag.has_value();
  if (captured) {
    camera = drag->saved;
    drag.reset();
  }
  if (!previous.value || !id.value) return;
  Window(cx.runtime, previous).with_context([&](const WindowRuntimeContext& old) {
    if (captured) old.release_pointer(id);
    old.release_keyboard_focus(id);
  });
}

EventResult Map::handle_event(const PlatformEvent& event, const WindowRuntimeContext& cx) {
  auto& s = *state_;
  if (!s.ready || s.owner != cx.current_window().runtime_id()) return EventResult::unhandled();
  auto& view = s.camera;
  const auto bounds = view.bounds();
  const auto* key = std::get_if<KeyboardKey>(&event);
  const auto* button = std::get_if<PointerButton>(&event);
  const auto* focus = std::get_if<WindowFocused>(&event);
  const bool owns_keys = s.element.value && cx.input.keyboard_focus_element_owner == s.element;
  if (!owns_keys || (focus && !focus->focused)) s.preedit = false;
  if (const auto* ime = std::get_if<ImeComposition>(&event)) {
    s.preedit = owns_keys && cx.input.focused && ime->phase == ImeCompositionPhase::update && !ime->text.empty();
    return EventResult::unhandled();
  }
  const auto left = button && button->button == MouseButton::left;
  if (s.drag) {
    const auto* moved = std::get_if<PointerMoved>(&event);
    const auto* capture = std::get_if<PointerCaptureChanged>(&event);
    const bool cancel = (focus && !focus->focused) || (capture && !capture->captured) ||
        (key && key->action == KeyAction::pressed && key->key_code == 27);
    const bool finish = left && !button->pressed;
    if (!moved && !finish && !cancel) return EventResult::unhandled();
    view = s.drag->saved;
    view.layout(bounds);
    if (!cancel) {
      const auto p = moved ? moved->position : button->position;
      const Point delta{p.x - s.drag->origin.x, p.y - s.drag->origin.y};
      if (std::hypot(delta.x, delta.y) >= 3) s.drag->moved = true;
      if (s.drag->moved) view.drag(delta);
      else if (finish && !contains(s.credit_box(), p)) s.selection = s.layer.pick(p);
    }
    if (finish || cancel) {
      s.drag.reset();
      cx.release_pointer(s.element);
    }
  } else if (left && button->pressed && contains(bounds, button->position)) {
    cx.request_keyboard_focus(s.element);
    if (button->click_count >= 2) view.zoom_at(1, button->position);
    else {
      s.drag = State::Drag{button->position, view};
      cx.capture_pointer(s.element);
    }
  } else if (const auto* wheel = std::get_if<PointerScrolled>(&event)) {
    if (!contains(bounds, wheel->position) || !wheel->delta.y) return EventResult::unhandled();
    const auto delta = wheel->delta.y / (wheel->precise ? 180.0 : 3.0);
    view.zoom_at(std::clamp(delta, -4.0, 4.0), wheel->position);
  } else if (key && key->action == KeyAction::pressed && !key->modifiers.alt &&
             !key->modifiers.control && !key->modifiers.super && owns_keys && !s.preedit &&
             !cx.input.pointer_captured && !cx.input.dragging) {
    const Point center{bounds.origin.x + bounds.size.width / 2, bounds.origin.y + bounds.size.height / 2};
    switch (key->key_code) {
      case 'N':
        if (!cx.input.focused || key->repeated || !s.step_selection(key->modifiers.shift))
          return EventResult::unhandled();
        break;
      case 27:
        if (!cx.input.focused || key->modifiers.shift || key->repeated || !s.selection)
          return EventResult::unhandled();
        s.selection.reset();
        break;
      case 36: view = *s.home; view.layout(bounds); s.selection.reset(); break;
      case 37: view.drag({64, 0}); break;
      case 38: view.drag({0, 64}); break;
      case 39: view.drag({-64, 0}); break;
      case 40: view.drag({0, -64}); break;
      case 33: case 107: case 187: view.zoom_at(1, center); break;
      case 34: case 109: case 189: view.zoom_at(-1, center); break;
      case 'R': if (!key->repeated) retry(); break;
      default: return EventResult::unhandled();
    }
  } else return EventResult::unhandled();
  cx.request_render();
  return EventResult::consumed_event();
}

} // namespace cgpui::maps
