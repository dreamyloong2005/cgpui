#include "picker_internal.hpp"

#include "cgpui/ui/runtime_context.hpp"

namespace cgpui {
using namespace dates_detail;

bool DatePicker::State::navigate(const KeyboardKey& key) {
  if (key.modifiers.alt || key.modifiers.super || key.modifiers.control) return false;
  const int column = static_cast<int>((weekday(cursor) + 7 - week_start) % 7);
  switch (key.key_code) {
    case 37: move(shift_days(cursor, -1)); break;
    case 38: move(shift_days(cursor, -7)); break;
    case 39: move(shift_days(cursor, 1)); break;
    case 40: move(shift_days(cursor, 7)); break;
    case 36: move(shift_days(cursor, -column)); break;
    case 35: move(shift_days(cursor, 6 - column)); break;
    case 33: invoke(key.modifiers.shift ? Action::back_year : Action::back_month); break;
    case 34: invoke(key.modifiers.shift ? Action::next_year : Action::next_month); break;
    case 13:
    case 32: if (!key.repeated) choose(cursor); break;
    case 'T': invoke(Action::today); break;
    case 'L': if (count() == 1) return false; invoke(Action::last_week); break;
    case 46: invoke(Action::clear); break;
    default: return false;
  }
  return true;
}

bool DatePicker::State::pointer(const PlatformEvent& event, const WindowRuntimeContext& cx) {
  if (editor && editor->handle_event(event, cx).consumed) return true;
  if (const auto* moved = std::get_if<PointerMoved>(&event)) {
    const auto day = hit_day(moved->position);
    if (day == hover) return false;
    hover = day;
    cx.request_render();
    return day.has_value();
  }
  if (std::holds_alternative<PointerExited>(event)) {
    if (hover) cx.request_render();
    hover.reset();
    return false;
  }
  const auto* click = std::get_if<PointerButton>(&event);
  if (!click || !click->pressed || click->button != MouseButton::left) return false;
  const auto pos = click->position;
  if (!contains(bounds, pos)) {
    leave_field(cx);
    return false;
  }
  for (unsigned i = 0; i < count(); ++i) {
    if (!contains(fields[i], pos)) continue;
    cx.request_keyboard_focus(ids[i]);
    focus_field(i, cx);
    return true;
  }
  if (editing) return_to = editing;
  leave_field(cx);
  cx.request_keyboard_focus(calendar);
  if (const auto day = hit_day(pos)) choose(*day);
  else {
    for (const auto& button : buttons) {
      if (!contains(button.bounds, pos)) continue;
      if (button.enabled) invoke(button.action);
      break;
    }
  }
  return true;
}

EventResult DatePicker::handle_event(const PlatformEvent& event, const WindowRuntimeContext& cx) {
  auto& s = *state_;
  if (const auto* focus = std::get_if<WindowFocused>(&event)) {
    s.window_focused = focus->focused;
    if (!s.window_focused) s.leave_field(cx);
    s.hover.reset();
    cx.request_render();
    return EventResult::unhandled();
  }
  if (!s.ready) return EventResult::unhandled();
  const bool input = std::holds_alternative<KeyboardKey>(event) ||
                     std::holds_alternative<TextInput>(event) ||
                     std::holds_alternative<ImeComposition>(event) ||
                     std::holds_alternative<ImeDeleteSurroundingText>(event);
  if (!(input ? s.keyboard(event, cx) : s.pointer(event, cx))) return EventResult::unhandled();
  cx.request_render();
  return EventResult::consumed_event();
}

} // namespace cgpui
