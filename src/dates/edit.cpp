#include "picker_internal.hpp"

#include "cgpui/ui/runtime_context.hpp"

#include <utility>

namespace cgpui {

void DatePicker::State::leave_field(const WindowRuntimeContext& cx) {
  if (!editor) return;
  // Drafts are mirrored on input. An accessibility action may have already
  // replaced them between the last keystroke and the next focus sync.
  if (editor->composing()) retired_preedit = true;
  editor->dismiss(cx);
  editor.reset();
  editing.reset();
}

void DatePicker::State::focus_field(unsigned i, const WindowRuntimeContext& cx) {
  if (editing == i) return;
  leave_field(cx);
  if (selection.anchor()) restore();
  return_to.reset();
  editing = i;
  editor = std::make_shared<dates_detail::Field>(drafts[i]);
}

bool DatePicker::take_cancelled_preedit() {
  return std::exchange(state_->retired_preedit, false);
}

bool DatePicker::has_focus(const WindowRuntimeContext& cx) const {
  const auto& s = *state_;
  const auto focus = cx.input_state().keyboard_focus_element_owner;
  return s.ready && s.calendar.value && (focus == s.calendar || focus == s.ids[0] ||
                                         (s.count() == 2 && focus == s.ids[1]));
}

void DatePicker::sync_focus(const WindowRuntimeContext& cx) {
  auto& s = *state_;
  const auto focus = cx.input_state().keyboard_focus_element_owner;
  s.focused = s.ready && s.window_focused && focus == s.calendar;
  for (unsigned i = 0; s.ready && s.window_focused && i < s.count(); ++i) {
    if (focus == s.ids[i]) {
      s.focus_field(i, cx);
      s.editor->layout(s.fields[i], cx);
      return;
    }
  }
  s.leave_field(cx);
}

void DatePicker::State::commit_fields(const WindowRuntimeContext& cx) {
  if (drafts[0].empty() && drafts[1].empty()) {
    selection.clear();
    restore();
  } else {
    const auto first = parse_date(drafts[0], locale);
    const auto last = count() == 1 ? first : parse_date(drafts[1], locale);
    if (!selection.apply({first.value_or(CivilDate{}), last.value_or(CivilDate{})})) return;
    move(*first);
  }
  return_to = editing;
  leave_field(cx);
  reset_fields();
  cx.request_keyboard_focus(calendar);
}

bool DatePicker::State::keyboard(const PlatformEvent& event, const WindowRuntimeContext& cx) {
  if (!window_focused) return false;
  const auto focus = cx.input_state().keyboard_focus_element_owner;
  const auto* key = std::get_if<KeyboardKey>(&event);
  // A platform may finish a cancelled composition after Tab has moved to
  // the other field. A fresh preedit starts its own composition instead.
  if (const auto* ime = std::get_if<ImeComposition>(&event); ime && retired_preedit) {
    retired_preedit = false;
    if (ime->phase != ImeCompositionPhase::update)
      return focus == ids[0] || (count() == 2 && focus == ids[1]);
  }
  if (key && key->key_code == 9) {
    // Runtime traverses the stable field / calendar nodes before dispatch.
    if (editor && focus != ids[*editing]) leave_field(cx);
    return false;
  }
  for (unsigned i = 0; i < count(); ++i) {
    if (focus != ids[i]) continue;
    focus_field(i, cx);
    // Tab or focus loss can retire this field inside the clipboard service.
    const auto current = editor;
    const bool was_composing = current->composing();
    if (current->handle_event(event, cx).consumed) {
      if (editor != current) return true;
      if (key && was_composing && !editor->composing()) retired_preedit = true;
      if (const auto text = editor->text(); drafts[i] != text) {
        drafts[i] = text;
        selection.cancel();
      }
      return true;
    }
    if (!key || key->action != KeyAction::pressed) return false;
    if (key->key_code == 13) {
      commit_fields(cx);
    } else if (key->key_code == 27) {
      leave_field(cx);
      restore();
      focus_field(i, cx);
    } else if (key->key_code == 40 || key->key_code == 115) {
      return_to = i;
      leave_field(cx);
      if (auto date = parse_date(drafts[i], locale)) move(*date);
      cx.request_keyboard_focus(calendar);
    } else return false;
    return true;
  }
  if (focus != calendar || !key || key->action != KeyAction::pressed) return false;
  if (key->key_code == 27) {
    restore();
    if (return_to) {
      cx.request_keyboard_focus(ids[*return_to]);
      return_to.reset();
    }
    return true;
  }
  return navigate(*key);
}

} // namespace cgpui
