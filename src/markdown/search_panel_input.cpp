#include "search_panel_internal.hpp"

#include "cgpui/ui/runtime_context.hpp"

#include <utility>

namespace cgpui::markdown::detail {

std::optional<unsigned> SearchPanel::field(std::optional<ElementId> owner) const {
  if (owner && open) {
    for (unsigned i = 0; i < 2; ++i)
      if (ids_[i] == owner) return i;
  }
  return {};
}

bool SearchPanel::composing() const {
  return fields_[0].composing() || fields_[1].composing();
}

bool SearchPanel::requesting_focus() const {
  return request_.has_value() || restore;
}

bool SearchPanel::cancel() {
  const bool draft = composing();
  for (auto& edit : fields_) edit.cancel();
  return draft;
}

bool SearchPanel::sync(std::optional<ElementId> owner, const WindowRuntimeContext& cx, bool& discard) {
  const auto target = field(owner);
  if (target != focused_ && cancel()) discard = true;
  focused_ = target;
  if (!focused_) return false;
  fields_[*focused_].install_ime(cx);
  return true;
}

void SearchPanel::release(const WindowRuntimeContext& cx) {
  if (const auto drag = std::exchange(dragging_, std::nullopt)) cx.release_pointer(ids_[*drag]);
}

bool SearchPanel::pointer(const PlatformEvent& event, const WindowRuntimeContext& cx, bool& discard) {
  if (const auto* move = std::get_if<PointerMoved>(&event); move && dragging_) {
    fields_[*dragging_].select(move->position, true);
    return true;
  }
  const auto* button = std::get_if<PointerButton>(&event);
  if (!button || button->button != MouseButton::left) return false;
  const auto p = button->position;
  if (!button->pressed) {
    if (!dragging_) return false;
    fields_[*dragging_].select(p, true);
    release(cx);
    return true;
  }
  if (!contains(bounds_, p)) return false;
  for (unsigned i = 0; i < 2; ++i) {
    if (!contains(boxes_[i], p)) continue;
    if (cancel()) discard = true;
    cx.request_keyboard_focus(ids_[i]);
    if (button->click_count > 1) fields_[i].select_all();
    else {
      fields_[i].select(p, false);
      dragging_ = i;
      cx.capture_pointer(ids_[i]);
    }
    return true;
  }
  for (unsigned i = 0; i < count; ++i) {
    if (!contains(buttons_[i], p)) continue;
    invoke(static_cast<Action>(i));
    if (open) cx.request_keyboard_focus(ids_[focused_.value_or(0)]);
    break;
  }
  return true;
}

bool SearchPanel::handle(const PlatformEvent& event, const WindowRuntimeContext& cx,
                         bool pane, bool& discard) {
  if (open && pointer(event, cx, discard)) return true;
  const auto target = field(cx.input_state().keyboard_focus_element_owner);
  if (!pane && !target) return false;
  if (const auto* key = std::get_if<KeyboardKey>(&event)) {
    if (key->action != KeyAction::pressed || key->modifiers.alt) return false;
    const auto code = key->key_code;
    const bool command = key->modifiers.control || key->modifiers.super;
    const bool shift = key->modifiers.shift;
    if (dragging_) return true;
    if (composing()) {
      if (code == 27 && cancel()) discard = true;
      return true;
    }
    if (command && !shift && (code == 'F' || code == 'H')) {
      if (!key->repeated) show(code == 'H');
      return true;
    }
    if (code == 114 && !command) { // F3, also available when the host reserves Ctrl+F.
      if (!open) show(false);
      else invoke(shift ? previous : next);
      return true;
    }
    if (open && code == 27) {
      invoke(close);
      return true;
    }
    if (target && code == 13) {
      if (!key->repeated) invoke(command && shift ? all : shift ? previous : *target ? replace : next);
      return true;
    }
  }
  if (!target) return false;
  if (const auto* ime = std::get_if<ImeComposition>(&event)) {
    if (std::exchange(discard, false) && ime->phase != ImeCompositionPhase::update) return true;
  }
  if (const auto* text = std::get_if<TextInput>(&event); text && text->composed &&
      std::exchange(discard, false)) return true;
  if (!fields_[*target].input(event, cx)) return false;
  status_.clear();
  return true;
}

} // namespace cgpui::markdown::detail
