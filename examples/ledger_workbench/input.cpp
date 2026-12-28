#include "panels.hpp"

#include "../dock/workspace.hpp"

namespace lab::workbench {
using namespace cgpui;

void Panels::collect_cancellations() {
  if (picker.take_cancelled_preedit()) ime_.retire(calendar_.owner);
  if (ledger.take_cancelled_preedit()) ime_.retire(table_.owner);
}

EventResult Panels::event(dock::Workspace& workspace, const PlatformEvent& event,
                          const ViewContext& cx) {
  const bool calendar = calendar_.owner == cx.window_runtime_id;
  const bool table = table_.owner == cx.window_runtime_id;
  const auto* key = std::get_if<KeyboardKey>(&event);
  const auto* button = std::get_if<PointerButton>(&event);
  const bool press = button && button->pressed && button->button == MouseButton::left;
  const bool keyboard = key || std::holds_alternative<TextInput>(event) ||
      std::holds_alternative<ImeComposition>(event) ||
      std::holds_alternative<ImeDeleteSurroundingText>(event);
  const auto activate = [&](PanelId panel, Mount& mount) {
    mount.keep_focus = true;
    workspace.session.select(panel);
  };
  if (table && ledger.editing() && !ledger.grid.has_focus(cx)) ledger.cancel(cx);
  if (keyboard && !key) {
    collect_cancellations();
    if (ime_.discard(event, cx.window_runtime_id)) return EventResult::consumed_event();
  }

  // Focus traversal is performed before dispatch. Reflect it in Dock without
  // letting a newly focused tab strip take the focus back from the field.
  if (key && key->key_code == 9 && !key->modifiers.control) {
    if (calendar && picker.has_focus(cx)) activate(dates, calendar_);
    if (table && ledger.grid.has_focus(cx)) activate(records, table_);
  }

  // A table drag can cross the calendar, and a tab drag can cross both.
  // Hover handlers must not swallow the motion/release of a captured pointer.
  const bool captured = cx.input_state().pointer_captured;
  // Reserve Dock's maximize/restore before a date field can interpret
  // Enter as a request to commit its (possibly incomplete) draft.
  if (calendar && key && key->key_code == 13 && key->modifiers.control &&
      !key->modifiers.alt && !captured && picker.has_focus(cx))
    return EventResult::unhandled();
  if (calendar && (!keyboard || picker.has_focus(cx)) &&
      !(captured && (button || std::holds_alternative<PointerMoved>(event)))) {
    auto result = picker.handle_event(event, cx);
    if (result.consumed) {
      if (press) {
        if (table) ledger.cancel(cx);
        activate(dates, calendar_);
      }
      apply(workspace);
      return result;
    }
  }
  if (!table || (keyboard && !ledger.grid.has_focus(cx))) return EventResult::unhandled();
  // Dock commands win over grid navigation, but not over text editing actions.
  if (key && key->modifiers.control && !captured) {
    const auto code = key->key_code;
    if (code == 'F' || code == 'M' || code == 'W' || code == 'S' || code == 'O' ||
        code == '0' || code == '1' || code == '2' || code == 9 || code == 13 ||
        code == 33 || code == 34 || (code == 36 && key->modifiers.shift) ||
        (!ledger.editing() && code >= 37 && code <= 40)) return EventResult::unhandled();
  }
  auto result = ledger.handle_event(event, cx);
  if (press && result.consumed) activate(records, table_);
  return result;
}

} // namespace lab::workbench
