#include "field_internal.hpp"

#include "cgpui/ui/detail/field_clipboard.hpp"
#include "cgpui/ui/runtime_context.hpp"

namespace cgpui::dates_detail {

void Field::compose(const ImeComposition& event) {
  if (event.phase == ImeCompositionPhase::update) {
    // An oversized preedit still belongs to the IME. Do not let its next
    // Enter accidentally submit the date behind the composition.
    model_.set_composition(accepts(event.text) ? text_composition_from_ime(event) : TextComposition{});
  } else if (event.phase == ImeCompositionPhase::commit &&
             !event.text.empty() && accepts(event.text)) {
    model_.set_composition_text(event.text);
    model_.commit_composition();
  } else {
    model_.cancel_composition();
  }
}

bool Field::keypress(const KeyboardKey& key, const WindowRuntimeContext& cx) {
  const auto code = key.key_code;
  if (composing()) {
    // Enter confirms a candidate, not the date. Other edits must wait for
    // the IME's commit/cancel, even if the preedit happens to be empty.
    if (code == 27 && key.action == KeyAction::pressed) model_.cancel_composition();
    return true;
  }
  switch (code) {
    case 9: case 13: case 27: case 40: case 115: return false;
  }
  if (key.action != KeyAction::pressed || key.modifiers.alt) return false;

  const bool command = key.modifiers.control || key.modifiers.super;
  const bool shift = key.modifiers.shift;
  if (command) {
    switch (code) {
      case 'A': model_.set_selection(0, model_.text().size()); return true;
      case 'C': case 'X': case 'V':
        if (auto edit = detail::field_clipboard_edit(model_, cx, code, clipboard_busy_); edit && !dismissed_) {
          if (edit->empty()) (void)model_.delete_forward();
          else if (accepts(*edit)) model_.insert_text(*edit, TextInsertHistoryPolicy::separate_edit);
        }
        return true;
      case 'Y': (void)model_.redo(); return true;
      case 'Z': (void)(shift ? model_.redo() : model_.undo()); return true;
    }
  }
  if (code == 8 || code == 46) {
    (void)(code == 8 ? model_.backspace() : model_.delete_forward());
    return true;
  }
  if (code == 35 || code == 36) {
    const auto at = code == 36 ? 0 : model_.text().size();
    model_.set_selection(shift ? model_.selection_anchor() : at, at);
    return true;
  }
  if (code != 37 && code != 39) return false;
  const bool left = code == 37;
  const auto range = model_.selection();
  if (!range.collapsed && !shift && !command) {
    const auto end = left ? range.start : range.end;
    model_.set_selection(end, end);
  } else {
    using enum TextEditAction;
    if (shift) {
      (void)model_.apply_edit_action(command ? (left ? extend_previous_word : extend_next_word)
                                             : (left ? extend_previous : extend_next));
    } else {
      (void)model_.apply_edit_action(command ? (left ? move_previous_word : move_next_word)
                                             : (left ? move_previous : move_next));
      model_.clear_selection();
    }
  }
  return true;
}

void Field::select(Point point, bool extend) {
  const auto at = hit_test_text_position(line_, content_, point).byte_offset;
  model_.set_selection(extend ? model_.selection_anchor() : at, at);
}

EventResult Field::handle_event(const PlatformEvent& event, const WindowRuntimeContext& cx) {
  if (dismissed_) return EventResult::unhandled();
  if (const auto* button = std::get_if<PointerButton>(&event)) {
    if (button->button != MouseButton::left) return EventResult::unhandled();
    if (!button->pressed) {
      if (!selecting_) return EventResult::unhandled();
      selecting_ = false;
      if (!composing()) select(button->position, true);
    } else {
      if (!contains(bounds_, button->position)) return EventResult::unhandled();
      selecting_ = !composing() && button->click_count <= 1;
      if (selecting_) select(button->position, false);
      else if (!composing()) model_.set_selection(0, model_.text().size());
    }
  } else if (const auto* motion = std::get_if<PointerMoved>(&event)) {
    if (!selecting_ || composing()) return EventResult::unhandled();
    select(motion->position, true);
  } else if (const auto* key = std::get_if<KeyboardKey>(&event)) {
    selecting_ = false;
    if (!keypress(*key, cx)) return EventResult::unhandled();
  } else if (const auto* ime = std::get_if<ImeComposition>(&event)) {
    selecting_ = false;
    compose(*ime);
  } else if (const auto* erase = std::get_if<ImeDeleteSurroundingText>(&event)) {
    (void)model_.delete_surrounding_text(erase->before_length, erase->after_length);
  } else if (const auto* input = std::get_if<TextInput>(&event)) {
    const auto mods = input->modifiers;
    if (!composing() && !mods.super && (!mods.control || mods.alt) &&
        !input->text.empty() && accepts(input->text)) model_.insert_text(input->text);
  } else {
    if (std::holds_alternative<PointerExited>(event) ||
        std::holds_alternative<PointerCaptureChanged>(event) ||
        std::holds_alternative<WindowFocused>(event)) selecting_ = false;
    return EventResult::unhandled();
  }
  cx.request_render();
  return EventResult::consumed_event();
}

} // namespace cgpui::dates_detail
