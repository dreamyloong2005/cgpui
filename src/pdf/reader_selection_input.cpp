#include "reader_internal.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <utility>

namespace cgpui::pdf {

void Reader::State::release_selection(const WindowRuntimeContext& cx) {
  if (std::exchange(selection.captured, false)) cx.release_pointer(element);
}

bool Reader::State::select_event(const PlatformEvent& event, const WindowRuntimeContext& cx) {
  auto& status = view.selection;
  if (!selection.dragging) release_selection(cx);
  if (!status.enabled) return false;
  const auto* button = std::get_if<PointerButton>(&event);
  const auto* key = std::get_if<KeyboardKey>(&event);
  const bool left = button && button->button == MouseButton::left;
  const bool pressed = key && key->action == KeyAction::pressed;
  if (selection.dragging) {
    const auto* focus = std::get_if<WindowFocused>(&event);
    const auto* capture = std::get_if<PointerCaptureChanged>(&event);
    if ((focus && !focus->focused) || (capture && !capture->captured) || (pressed && key->key_code == 27)) {
      selection.clear(status);
      release_selection(cx);
      return true;
    }
    const auto* move = std::get_if<PointerMoved>(&event);
    if (move || (left && !button->pressed)) {
      const auto p = move ? move->position : button->position;
      if (const auto hit = papers.hit(p, bounds, view.rotation, true)) selection.extend(status, *hit, false);
      if (!move) {
        selection.finish();
        release_selection(cx);
      }
      return true;
    }
    // Allow the continuous reader to scroll between drag endpoints.
    if (!view.continuous && std::holds_alternative<PointerScrolled>(event)) return true;
    return left || pressed;
  }
  if (const auto* focus = std::get_if<WindowFocused>(&event); focus && !focus->focused && selection.keyboard_active()) {
    if (status.phase == SelectionPhase::loading) {
      selection.clear(status);
      return true;
    }
    selection.cache.reset();
  }
  if (left && button->pressed && contains(bounds, button->position)) {
    clear_link();
    cx.request_keyboard_focus(element);
    clear_search();
    if (const auto hit = papers.hit(button->position, bounds, view.rotation, false)) {
      selection.extend(status, *hit, true);
      selection.captured = true;
      cx.capture_pointer(element);
    } else selection.clear(status);
    return true;
  }
  if (!pressed || key->modifiers.alt || cx.input_state().keyboard_focus_element_owner != element) return false;
  if (key->key_code == 27 && status.phase != SelectionPhase::idle) {
    selection.clear(status);
    return true;
  }
  if (key->key_code == 'C' && !key->modifiers.shift && key->modifiers.control != key->modifiers.super) {
    if (status.phase == SelectionPhase::ready && !key->repeated) {
      // The clipboard service may re-enter the host; do not pass a view
      // into a selection that a new document can invalidate.
      const auto text = selection.result.text;
      (void)cx.runtime.write_clipboard_text(text);
    }
    return true;
  }
  return select_key(*key);
}

} // namespace cgpui::pdf
