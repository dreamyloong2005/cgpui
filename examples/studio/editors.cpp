#include "panels.hpp"
#include "cgpui/ui/runtime_context.hpp"

namespace lab::studio {
using namespace cgpui;

void Panels::collect_ime(PanelId id, WindowRuntimeId window) {
  if ((id == dates && calendar.take_cancelled_preedit()) ||
      (id == notes && notebook.workspace.take_cancelled_preedit()))
    ime_.retire(window);
}

void Panels::sync(const ViewContext& cx) {
  const auto id = cx.window_runtime_id;
  const bool note = owner(notes) == id, date = owner(dates) == id;
  if (!note && !date) return;
  // Retire the previous placement first so it cannot erase the newly
  // focused field's candidate rect.
  const bool date_focus = date && calendar.has_focus(cx);
  if (date && !date_focus) calendar.sync_focus(cx);
  if (note) notebook.workspace.sync_focus(cx);
  if (date_focus) calendar.sync_focus(cx);
  if (note) collect_ime(notes, id);
  if (date) collect_ime(dates, id);
}

} // namespace lab::studio
