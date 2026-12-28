#include "editor_internal.hpp"

#include "cgpui/ui/detail/field_clipboard.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>

namespace cgpui {
namespace {

bool single_line(const TextModel& model, std::string_view text) {
  constexpr std::size_t limit = 65'536;
  const auto selection = model.selection();
  return !text.empty() && text.size() <= limit &&
      model.text().size() - (selection.end - selection.start) <= limit - text.size() &&
      std::ranges::none_of(text, [](unsigned char c) { return c < 32 || c == 127; });
}

} // namespace

void GridEditor::State::composition(const ImeComposition& ime) {
  switch (ime.phase) {
    case ImeCompositionPhase::update:
      if (ime.text.empty() || single_line(model, ime.text))
        model.set_composition(text_composition_from_ime(ime));
      else model.cancel_composition();
      break;
    case ImeCompositionPhase::commit:
      if (single_line(model, ime.text)) {
        model.set_composition_text(ime.text);
        model.commit_composition();
      } else model.cancel_composition();
      break;
    case ImeCompositionPhase::cancel:
      model.cancel_composition();
      break;
  }
}

void GridEditor::State::keyboard(const KeyboardKey& event, const WindowRuntimeContext& cx) {
  if (event.action != KeyAction::pressed) return;
  if (model.has_composition()) {
    if (event.key_code == 27) model.cancel_composition();
    return;
  }
  const bool command = event.modifiers.control || event.modifiers.super;
  const bool shift = event.modifiers.shift;
  if (event.modifiers.alt) return;
  if (command) {
    switch (event.key_code) {
      case 'A': model.set_selection(0, model.text().size()); return;
      case 'Z': if (shift) (void)model.redo(); else (void)model.undo(); return;
      case 'Y': (void)model.redo(); return;
      case 'C': case 'X': case 'V':
        if (auto edit = detail::field_clipboard_edit(model, cx, event.key_code, clipboard_busy); edit && !retired) {
          if (edit->empty()) (void)model.backspace();
          else if (single_line(model, *edit)) model.insert_text(*edit, TextInsertHistoryPolicy::separate_edit);
        }
        return;
    }
  }
  using enum TextEditAction;
  const auto action = [&](TextEditAction move, TextEditAction extend) {
    (void)model.apply_edit_action(shift ? extend : move);
    if (!shift) model.clear_selection();
  };
  const auto range = model.selection();
  if (!shift && !command && !range.collapsed && (event.key_code == 37 || event.key_code == 39)) {
    const auto pos = event.key_code == 37 ? range.start : range.end;
    model.set_selection(pos, pos);
    return;
  }
  switch (event.key_code) {
    case 8: (void)model.backspace(); break;
    case 46: (void)model.delete_forward(); break;
    case 35: action(move_line_end, extend_line_end); break;
    case 36: action(move_line_start, extend_line_start); break;
    case 37:
      if (command) action(move_previous_word, extend_previous_word);
      else action(move_previous, extend_previous);
      break;
    case 39:
      if (command) action(move_next_word, extend_next_word);
      else action(move_next, extend_next);
      break;
  }
}

EventResult GridEditor::handle_event(const PlatformEvent& event, const WindowRuntimeContext& cx) {
  auto& s = *state_;
  if (s.retired) return EventResult::unhandled();
  auto& model = s.model;
  if (const auto* key = std::get_if<KeyboardKey>(&event)) {
    if (!composing() && (key->key_code == 13 || key->key_code == 27))
      return EventResult::unhandled();
    s.keyboard(*key, cx);
  } else if (const auto* ime = std::get_if<ImeComposition>(&event)) {
    s.composition(*ime);
  } else if (const auto* erase = std::get_if<ImeDeleteSurroundingText>(&event)) {
    (void)model.delete_surrounding_text(erase->before_length, erase->after_length);
  } else if (const auto* input = std::get_if<TextInput>(&event)) {
    const auto modifiers = input->modifiers;
    if (!composing() && (!modifiers.control || modifiers.alt) && !modifiers.super &&
        single_line(model, input->text)) model.insert_text(input->text);
  } else if (const auto* click = std::get_if<PointerButton>(&event);
             click && click->button == MouseButton::left && contains(s.cell, click->position)) {
    if (click->pressed && !composing()) {
      const auto line = measure_text(model.text(), s.style.font, s.style.font_size, cx.scale);
      const auto offset = hit_test_text_position(line, s.content, click->position).byte_offset;
      if (click->click_count > 1) model.set_selection(0, model.text().size());
      else model.set_selection(offset, offset);
    }
  } else return EventResult::unhandled();
  cx.request_render();
  return EventResult::consumed_event();
}

} // namespace cgpui
