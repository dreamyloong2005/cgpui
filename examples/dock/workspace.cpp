#include "workspace.hpp"

namespace lab::dock {
using namespace cgpui;

DockLayout Workspace::initial() const {
  if (content) return content->initial();
  return {.nodes = {{1, DockTabs{{1, 2}, 1}}, {2, DockTabs{{3, 4}, 3}}, {3, DockTabs{{5, 6}, 5}},
                    {4, DockSplit{DockAxis::horizontal, 0.64F, 2, 3}},
                    {5, DockSplit{DockAxis::horizontal, 0.26F, 1, 4}}},
          .windows = {{dock_main, DockWindow{5, 2}}}};
}

Workspace::Workspace(const Desktop& desktop, Content* custom)
    : content(custom),
      session(custom ? custom->tabs() : std::vector<TabItem>{
                  {1, "Project"}, {2, "Search"}, {3, "main.cpp"}, {4, "Notes"},
                  {5, "Outline"}, {6, "Tasks"}},
              {.open = [this](DockWindowId id, Rect bounds) { return open(id, bounds); },
               .retire = [this](DockWindowId id) { retire(id); },
               .confirm_close = [this](PanelId panel) { return confirm(panel); },
               .changed = [this] {
                 preview.reset();
                 if (content && runtime) content->changed(*this);
                 redraw();
               }}), desktop_(desktop) {
  session.restore(initial());
  if (content) return;
  for (const auto& [id, text] : std::map<PanelId, std::string>{
           {1, "src / dock / model.cpp"}, {2, "Find in workspace"}, {3, "int main() { return 0; }"},
           {4, "Draft a layout"}, {5, "main ( )"}, {6, "Review changes"}})
    documents.try_emplace(id, text);
}

void Workspace::attach(AppContext& app, WindowRuntimeId main) {
  runtime = &app.runtime;
  windows[dock_main] = main.value ? main : runtime->root_window_runtime_id();
  runtime->set_after_event_callback([this](const ViewContext& cx, const EventDispatchRecord& e) {
    if (e.event_kind != EventKind::window_close_requested) return;
    for (const auto& [id, runtime_id] : windows) {
      if (runtime_id != cx.window_runtime_id || id == dock_main) continue;
      // The native close is already in progress; don't post another one.
      const auto closing = id;
      windows.erase(closing);
      if (!session.return_window(closing)) {
        windows.emplace(closing, cx.window_runtime_id);
        (void)cx.cancel_window_close();
      }
      return;
    }
  });
}

bool Workspace::open(DockWindowId id, Rect bounds) {
  const auto* main = record(dock_main);
  if (!main) return false;
  WindowOptions options;
  options.title("Dock   /   Floating group");
  options.descriptor.kind = WindowKind::floating;
  // Keep the last good sample for change detection, not for positioning
  // new windows while enumeration is unavailable.
  if (native_drop_available() && !outputs_current_) options.size(bounds.size);
  else desktop_.prepare(options, constrain_dock_frame(bounds, {}, displays_), main);
  auto result = AppContext{*runtime}.try_open_window(options, make_workspace(*this, id));
  if (!result || !Window(*runtime, result->runtime_id).active()) {
    status = !result ? result.error().message : "Cannot activate floating window";
    return false;
  }
  windows.emplace(id, result->runtime_id);
  return true;
}

void Workspace::retire(DockWindowId id) {
  auto node = windows.extract(id);
  if (node.empty()) return;
  // Release input on the old owner before a synchronous native close.
  if (content) content->changed(*this);
  const auto* record = runtime->window_runtime_record(node.mapped());
  if (record && record->active && record->window) record->window->request_close();
}

void Workspace::redraw() {
  for (const auto& [id, runtime_id] : windows) Window(*runtime, runtime_id).request_render();
}

bool Workspace::confirm(PanelId panel) {
  if (content) return true;
  if (!documents.at(panel).can_undo()) return true;
  auto result = AppContext{*runtime}.try_show_native_message_dialog({
      .kind = NativeMessageDialogKind::question, .buttons = NativeMessageDialogButtons::yes_no,
      .title = "Close panel?", .message = session.panel(panel).title +
          " has edits. Close the tab and keep the document in memory?"});
  return result && result->response == NativeMessageDialogResponse::yes;
}

} // namespace lab::dock
