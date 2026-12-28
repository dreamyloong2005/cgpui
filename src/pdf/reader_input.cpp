#include "reader_internal.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <cmath>

namespace cgpui::pdf {

void Reader::State::set_owner(const WindowRuntimeContext& cx, WindowRuntimeId next) {
  if (owner == next) return;
  const auto previous = owner;
  const auto id = element;
  const bool captured = drag.has_value() || selection.captured;
  if (previous.value) selection.clear(view.selection);
  selection.captured = false;
  selection.preedit = false;
  papers.count = 0;
  clear_link();
  drag.reset();
  element = {};
  view.ready = false;
  view.page_bounds = {};
  owner = next;
  // IDs are window-local; detach first in case release sends a synchronous
  // capture change from the old window.
  if (previous.value && id.value) {
    Window(cx.runtime, previous).with_context([&](const WindowRuntimeContext& old) {
      if (captured) old.release_pointer(id);
      old.release_keyboard_focus(id);
    });
  }
}

EventResult Reader::handle_event(const PlatformEvent& event, const WindowRuntimeContext& cx) {
  auto& s = *state_;
  if (!s.bounds.size.width || !s.element.value || s.owner != cx.window().runtime_id())
    return EventResult::unhandled();
  const auto* key = std::get_if<KeyboardKey>(&event);
  const bool owns_keys = cx.input.keyboard_focus_element_owner == s.element;
  if (!owns_keys || !cx.input.focused) s.selection.preedit = false;
  if (const auto* ime = std::get_if<ImeComposition>(&event)) {
    s.selection.preedit = owns_keys && cx.input.focused &&
        ime->phase == ImeCompositionPhase::update && !ime->text.empty();
    return EventResult::unhandled();
  }
  // A declined selection key must not fall through and turn a page.
  if (key && !s.drag && !s.selection.dragging &&
      (s.selection.preedit || cx.input.pointer_captured || cx.input.dragging ||
       (!cx.input.focused && (s.view.selection.enabled || key->key_code == 'T'))))
    return EventResult::unhandled();
  if (!s.drag && s.select_event(event, cx)) {
    cx.request_render();
    return EventResult::consumed_event();
  }
  const auto* button = std::get_if<PointerButton>(&event);
  const bool left = button && button->button == MouseButton::left;
  if (s.drag) {
    const auto* move = std::get_if<PointerMoved>(&event);
    const auto* focus = std::get_if<WindowFocused>(&event);
    const auto* capture = std::get_if<PointerCaptureChanged>(&event);
    const bool cancel = (focus && !focus->focused) || (capture && !capture->captured) ||
                        (key && key->action == KeyAction::pressed && key->key_code == 27);
    const bool finish = left && !button->pressed;
    if (!cancel && !finish && !move) return EventResult::unhandled();
    const auto [start, original, anchor] = *s.drag;
    const auto p = cancel ? start : finish ? button->position : move->position;
    if (std::isfinite(p.x) && std::isfinite(p.y)) {
      if (p.x != start.x || p.y != start.y) s.clear_search();
      s.offset = {original.x + p.x - start.x, original.y + p.y - start.y};
      if (s.view.continuous) s.scroll(anchor, start.y - p.y);
    }
    if (cancel || finish) {
      s.drag.reset();
      cx.release_pointer(s.element);
    }
  } else if (left && button->pressed && contains(s.bounds, button->position)) {
    s.clear_link();
    cx.request_keyboard_focus(s.element);
    if ((s.view.ready && s.view.zoom > 100) || (s.view.continuous && s.view.pages)) {
      if (s.view.search.phase == SearchPhase::searching) s.clear_search();
      s.drag = detail::Drag{button->position, s.offset, {s.view.page, s.view.page_offset}};
      cx.capture_pointer(s.element);
    }
  } else if (const auto* wheel = std::get_if<PointerScrolled>(&event)) {
    if (!contains(s.bounds, wheel->position) || !wheel->delta.y || !std::isfinite(wheel->delta.y))
      return EventResult::unhandled();
    if (s.view.continuous) scroll_by(-wheel->delta.y * (wheel->precise ? 1.0 : 72.0));
    else zoom_by(wheel->delta.y > 0 ? 1 : -1);
  } else if (key && key->action == KeyAction::pressed && !key->modifiers.alt &&
             cx.input_state().keyboard_focus_element_owner == s.element) {
    const auto code = key->key_code;
    if (code == 187 || code == 107 || code == '+' || code == '=') zoom_by(1);
    else if (code == 189 || code == 109 || code == '-') zoom_by(-1);
    else if (code == '0') reset_view();
    else if (key->modifiers.control || key->modifiers.super) return EventResult::unhandled();
    else if (code == 'T') {
      if (!key->repeated) set_text_selection(!s.view.selection.enabled);
    } else if (code == 'C') {
      if (!key->repeated) set_continuous(!s.view.continuous);
    } else if (s.view.continuous && (code == 38 || code == 40)) scroll_by(code == 38 ? -48 : 48);
    else if (code == 'R') rotate();
    else if (code == 36) go_to(0);
    else if (code == 35) go_to(s.view.pages - 1);
    else if (code == 33 || code == 37) go_to(s.view.page - 1);
    else if (code == 34 || code == 39) go_to(s.view.page + 1);
    else if (code == 116) retry();
    else return EventResult::unhandled();
  } else return EventResult::unhandled();
  cx.request_render();
  return EventResult::consumed_event();
}

} // namespace cgpui::pdf
