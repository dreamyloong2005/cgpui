#include "scene.hpp"

#include "cgpui/ui/runtime_context.hpp"

#include <utility>

namespace lab::pdf {
using namespace cgpui;

bool Scene::search_pointer(const PlatformEvent& event, const ViewContext& cx) {
  if (const auto* move = std::get_if<PointerMoved>(&event); move && selecting_) {
    field_.select(move->position, true);
    return true;
  }
  const auto* button = std::get_if<PointerButton>(&event);
  if (!button || button->button != MouseButton::left) return false;
  if (!button->pressed) {
    if (!std::exchange(selecting_, false)) return false;
    field_.select(button->position, true);
    cx.release_pointer(field_id_);
    return true;
  }
  if (!contains(field_box_, button->position) || cx.input_state().pointer_captured) return false;
  cancel_draft();
  cx.request_keyboard_focus(field_id_);
  if (button->click_count > 1) field_.select_all();
  else {
    field_.select(button->position, false);
    selecting_ = true;
    cx.capture_pointer(field_id_);
  }
  return true;
}

// A cancelled draft can finish when a different panel owns input. Consume
// its terminal event before dispatching to any modal control.
bool Scene::drain_draft(const PlatformEvent& event) {
  if (!discard_commit_) return false;
  if (std::holds_alternative<ImeDeleteSurroundingText>(event)) return true;
  const auto* ime = std::get_if<ImeComposition>(&event);
  const auto* text = std::get_if<TextInput>(&event);
  if (!ime && (!text || !text->composed)) return false;
  discard_commit_ = false;
  return !ime || ime->phase != ImeCompositionPhase::update;
}

bool Scene::search_input(const PlatformEvent& event, const ViewContext& cx) {
  if (const auto* focus = std::get_if<WindowFocused>(&event)) {
    blurred_ = !focus->focused;
    if (blurred_) {
      cancel_draft();
      if (std::exchange(selecting_, false)) cx.release_pointer(field_id_);
    }
    // Let the reader see a focus loss too: it may own a page drag.
    if (searching_) cx.request_render();
    return false;
  }
  if (const auto* capture = std::get_if<PointerCaptureChanged>(&event); capture && !capture->captured)
    selecting_ = false;
  const auto* ime = std::get_if<ImeComposition>(&event);
  const auto* text = std::get_if<TextInput>(&event);
  if (!ready || blurred_ || cx.viewport_size.width < search_min_width) return false;
  if (searching_ && search_pointer(event, cx)) return true;
  const auto* key = std::get_if<KeyboardKey>(&event);
  if (!key && !ime && !text && !std::holds_alternative<ImeDeleteSurroundingText>(event)) return false;
  const auto input = cx.input_state();
  const auto owner = input.keyboard_focus_element_owner;
  if (!owner || input.pointer_captured) return false;
  const bool field = searching_ && owner == field_id_;
  if (key) {
    if (key->action != KeyAction::pressed || key->modifiers.alt) return false;
    const auto code = key->key_code;
    const bool command = key->modifiers.control || key->modifiers.super;
    const bool f3 = code == 114 && !command;
    if (field && field_.composing()) {
      if (code == 27) cancel_draft();
      return true;
    }
    if ((code == 'F' && command && !key->modifiers.shift) || (f3 && !searching_)) {
      const auto status = reader.status();
      if (!status.pages || generation_ != status.generation) return false;
      if (!key->repeated) {
        searching_ = focus_field_ = true;
        field_.select_all();
      }
      return true;
    }
    if (searching_ && code == 27) {
      if (!key->repeated) close_search(cx);
      return true;
    }
    if (searching_ && (f3 || (field && code == 13 && !command))) {
      if (!key->repeated && !field_.text().empty())
        (void)reader.find(field_.text(), key->modifiers.shift);
      return true;
    }
  }
  if (!field) return false;
  const std::string before(field_.text());
  if (!field_.input(event, cx)) return false;
  if (before != field_.text()) reader.clear_search();
  return true;
}

} // namespace lab::pdf
