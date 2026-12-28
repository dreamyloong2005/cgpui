#include "progress.hpp"

#include "cgpui/ui/runtime.hpp"

#include <charconv>
#include <variant>

namespace lab {
using namespace cgpui;
namespace {
// Stored on the keyed element, not in the shared progress model. Neither
// candidate text nor the draft is exposed via the accessibility value.
struct NumberEdit {
  std::string draft;
  std::string preedit;
  bool composing = false;

  bool accepts(const std::string& text) const {
    return text.size() <= 3 - draft.size() && text.find_first_not_of("0123456789") == std::string::npos;
  }

  void finish(const std::string& text) {
    if (composing && accepts(text)) draft += text;
    composing = false;
    preedit.clear();
  }
};
} // namespace

void Progress::sync_number(const ViewContext& cx) {
  const bool was_editing = editing_;
  const bool focused = number_id_.value &&
      cx.current_window().input_state().keyboard_focus_element_owner == number_id_;
  auto* edit = number_id_.value ? cx.element_state<NumberEdit>(number_id_) : nullptr;
  if (focused && !edit) edit = cx.emplace_element_state<NumberEdit>(number_id_);
  editing_ = focused && edit;
  composing_ = editing_ && edit->composing;
  if (!editing_) {
    if (edit) *edit = {};
    number_text_ = std::to_string(percent_);
    if (was_editing) cx.platform_window.set_ime_text_input_placement(std::nullopt);
    return;
  }
  number_text_ = edit->draft + edit->preedit;
  const Rect caret{{number_.origin.x + 6 + 10 * float(number_text_.size()), number_.origin.y + 2}, {1, 20}};
  const auto& old = cx.platform_window.state().ime_text_input_placement;
  if (was_editing && old && old->surrounding_text == edit->draft &&
      old->rect.origin.x == caret.origin.x && old->rect.origin.y == caret.origin.y) return;
  cx.platform_window.set_ime_text_input_placement(ImeTextInputPlacement{
      .rect = caret, .candidate_rect = caret, .byte_offset = edit->draft.size(),
      .surrounding_text = edit->draft, .selection_anchor = edit->draft.size()});
}

EventResult Progress::edit_number(const PlatformEvent& event, const ViewContext& cx) {
  // Traversal and pointer activation already changed the runtime focus.
  // Drop drafts on the transition, even if redraws are coalesced.
  const auto* key = std::get_if<KeyboardKey>(&event);
  if (key && key->key_code == 9 && key->action == KeyAction::pressed &&
      !key->modifiers.control && !key->modifiers.alt && !key->modifiers.super) {
    sync_number(cx);
    cx.request_render();
    return EventResult::consumed_event();
  }
  const auto* button = std::get_if<PointerButton>(&event);
  if (button && button->pressed && button->button == MouseButton::left && contains(number_, button->position)) {
    cx.request_keyboard_focus(number_id_);
    cx.request_render();
    return EventResult::consumed_event();
  }
  if (cx.input_state().keyboard_focus_element_owner != number_id_) {
    if (editing_ || (button && button->pressed)) sync_number(cx);
    return EventResult::unhandled();
  }
  auto* edit = cx.element_state_or_init<NumberEdit>(number_id_);
  if (!edit) return EventResult::unhandled();
  const auto* focus = std::get_if<WindowFocused>(&event);
  if ((focus && !focus->focused) || (button && button->pressed && button->button == MouseButton::left)) {
    *edit = {};
    cx.blur(number_id_);
    cx.request_render();
    return EventResult::unhandled();
  }

  if (const auto* ime = std::get_if<ImeComposition>(&event)) {
    // A commit without a live update could belong to a removed field.
    if (ime->phase == ImeCompositionPhase::update) {
      // A platform may send an empty update just before committing. It
      // can continue a live composition, never start one in a new field.
      if (!ime->text.empty()) edit->composing = true;
      edit->preedit = edit->accepts(ime->text) ? ime->text : "";
    } else if (ime->phase == ImeCompositionPhase::commit) edit->finish(ime->text);
    else edit->finish({});
  } else if (const auto* text = std::get_if<TextInput>(&event)) {
    if (text->composed) edit->finish(text->text);
    else if (!edit->composing && edit->accepts(text->text)) edit->draft += text->text;
  } else if (key && key->action == KeyAction::pressed) {
    if (key->key_code == 27) {
      *edit = {};
      cx.blur(number_id_);
    } else if (edit->composing) return EventResult::unhandled();
    else if (key->key_code == 8) {
      if (!edit->draft.empty()) edit->draft.pop_back();
    } else if (key->key_code == 13) {
      int value = 0;
      const auto* first = edit->draft.data();
      if (std::from_chars(first, first + edit->draft.size(), value).ec == std::errc{} && value <= 100) {
        set_percent(value);
        *edit = {};
        cx.blur(number_id_);
      }
    } else return EventResult::unhandled();
  } else return EventResult::unhandled();
  cx.request_render();
  return EventResult::consumed_event();
}

} // namespace lab
