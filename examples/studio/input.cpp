#include "panels.hpp"
#include "../dock/workspace.hpp"

namespace lab::studio {
using namespace cgpui;

EventResult Panels::route(PanelId id, const PlatformEvent& event, const ViewContext& cx) {
  switch (id) {
    case table: return data.handle_event(event, cx);
    case plot: return signal.handle_event(event, cx);
    case notes: return notebook.workspace.handle_event(event, cx);
    case paper: return book.reader.handle_event(event, cx);
    case islands: return atlas.map.handle_event(event, cx);
    case video: return movie.event(event, cx);
    case orbit: return object.model.handle_event(event, cx);
    case dates: return calendar.handle_event(event, cx);
    default: return EventResult::unhandled();
  }
}

EventResult Panels::event(dock::Workspace& workspace, const PlatformEvent& event, const ViewContext& cx) {
  const auto* key = std::get_if<KeyboardKey>(&event);
  const auto* button = std::get_if<PointerButton>(&event);
  const auto input = cx.input_state();
  if (ime_.discard(event, cx.window_runtime_id)) return EventResult::consumed_event();
  if (key && key->modifiers.control && !key->modifiers.alt) {
    const auto code = key->key_code;
    if (code >= '3' && code <= '8') {
      if (!input.pointer_captured && key->action == KeyAction::pressed && !key->repeated) {
        const auto group = static_cast<Group>(code - '3');
        if (!workspace.replace_panels(layout_for(group))) workspace.status = "Could not switch layout";
        else workspace.status.clear();
      }
      return EventResult::consumed_event();
    }
    // F3 opens Find without stealing Ctrl+F (float). Only inside a search
    // field does Ctrl+Shift+Enter mean replace all rather than maximize.
    if (code == 13 && key->modifiers.shift && owner(notes) == cx.window_runtime_id &&
        notebook.workspace.search_focused(cx)) return route(notes, event, cx);
    if (code == 'F' || code == 'M' || code == 'W' || code == 'O' || code == 'S' ||
        code == 9 || code == 13 || code == 33 || code == 34 || (code >= 37 && code <= 40) ||
        (code == 36 && key->modifiers.shift) || (code >= '0' && code <= '2'))
      return EventResult::unhandled();
  }
  const auto activate = [&](PanelId id, Mount& m) {
    m.clicked = true;
    workspace.session.select(id);
  };
  if (key && key->key_code == 9 && input.keyboard_focus_element_owner) {
    // Traversal happens before view dispatch. Do not guess ids from tree order.
    const auto tree = cx.accessibility_snapshot();
    const auto* node = tree.node(*input.keyboard_focus_element_owner);
    if (node && node->bounds) {
      const auto [p, size] = *node->bounds;
      for (auto& [id, m] : mounts_) {
        if (m.owner != cx.window_runtime_id || !m.ready ||
            !contains(m.bounds, {p.x + size.width / 2, p.y + size.height / 2})) continue;
        activate(id, m);
        break;
      }
    }
  }
  const bool motion = button || std::holds_alternative<PointerMoved>(event);
  const auto* focus = std::get_if<WindowFocused>(&event);
  const auto* capture = std::get_if<PointerCaptureChanged>(&event);
  const bool lost = (focus && !focus->focused) || (capture && !capture->captured);
  for (auto& [id, m] : mounts_) {
    if (m.owner != cx.window_runtime_id || !m.ready) continue;
    if (lost) m.captured = false;
    if (input.pointer_captured && motion && !m.captured) continue; // Dock drag or another pane
    if (id == table && key && !data.grid.has_focus(cx) && !m.captured) continue;
    const auto result = route(id, event, cx);
    collect_ime(id, m.owner);
    if (!result.consumed || lost) continue;
    if (button && button->button == MouseButton::left && button->pressed) activate(id, m);
    // cx.input is the dispatch snapshot, before route() acquired capture.
    m.captured = cx.current_window().input_state().pointer_captured;
    return result;
  }
  return EventResult::unhandled();
}

} // namespace lab::studio
