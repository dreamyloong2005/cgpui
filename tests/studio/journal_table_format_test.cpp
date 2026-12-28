// Exercise the mounted Notes event path in simulated Studio windows.
#include "../../examples/studio/panels.hpp"
#include "../../examples/dock/workspace.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <iostream>
#include <map>
#include <string>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using namespace lab::studio;
  constexpr KeyboardModifiers ctrl{.control = true}, both{.shift = true, .control = true};
  constexpr cgpui::markdown::TableRange reverse{9, 2, 1, 0, 0};
  Panels panels({});
  lab::dock::Workspace workspace(lab::dock::native_desktop(), &panels);
  TestApp app;
  FrameObserver observer(app);
  auto w = app.open_window(WindowOptions{}.size(1440, 860), lab::dock::make_workspace(workspace));
  w.draw_frame();
  const auto key = [](const TestAppWindow& win, unsigned code, KeyboardModifiers mods = {}) {
    win.dispatch_keystroke({.key_code = code, .modifiers = mods});
    if (win.active()) win.draw_frame();
  };
  key(w, '4', ctrl);
  auto& notebook = panels.notebook.workspace;
  auto& e = notebook.editor();
  const auto& doc = e.document();
  const std::string initial(doc.source());
  CHECK(doc.blocks().size() == 10'000 && doc.line(9) == "Station | Depth | Visibility");
  const auto tail = doc.blocks().back().id;
  const auto revision = e.revision();
  const auto prefix = initial.substr(0, doc.line_start(9)), suffix = initial.substr(doc.line_start(13));
  const auto line = "Line 10 of " + std::to_string(doc.line_count()) + ": ";
  const auto mounted = [&](const TestAppWindow& win) {
    const auto frame = observer.latest(win);
    if (!frame || panels.owner(notes) != win.runtime_id() || !panels.ready(notes) || !notebook.preview_active())
      return false;
    const auto s = std::ranges::find(frame->nodes, "Markdown source", &NodeSample::name);
    const auto p = std::ranges::find(frame->nodes, "Markdown preview", &NodeSample::name);
    return s != frame->nodes.end() && p != frame->nodes.end() && p->element_id &&
           p->element_id == frame->input.keyboard_focus_element_owner &&
           s->value == line + std::string(doc.line(9)) + "  [Cells 3:2 to 1:1]" &&
           p->value == line + "Station │ Depth │ Visibility  [Cells 3:2 to 1:1]";
  };
  const auto matches = [&](const std::string& marker) {
    const auto field = [&](const char* word) { return marker + word + marker; };
    const auto table_text = field("Station") + " | " + field("Depth") + " | Visibility\n:--- | ---: | ---:\n" +
                            field("East pier") + " | " + field("3.4 m") + " | Clear\n" +
                            field("South buoy") + " | " + field("8.1 m") + " | Haze\n";
    return doc.source() == prefix + table_text + suffix && doc.blocks().size() == 10'000 &&
           doc.blocks().back().id == tail && e.table_range() == reverse && e.anchor() == prefix.size() &&
           e.head() == prefix.size() + field("Station").size();
  };

  // Ctrl+arrows belong to Dock. Select via the real preview hit boxes,
  // including the transition over the alignment row to the header.
  CHECK(app.write_to_clipboard("untouched"));
  key(w, 117);
  PaintList list;
  notebook.paint(list, workbench_theme({}));
  std::map<std::string, Point> hits;
  for (const auto& cmd : list.commands()) {
    if (cmd.kind != PaintCommandKind::text) continue;
    const auto p = cmd.text.bounds.origin;
    hits[cmd.text.content] = {p.x + 1, p.y + 7};
  }
  CHECK(hits.contains("8.1 m") && hits.contains("Station"));
  CHECK(w.dispatch_platform_event(PointerButton{.button = MouseButton::left, .pressed = true,
                                                .click_count = 2, .position = hits.at("8.1 m")}));
  CHECK(w.input_state().pointer_captured && e.copy_table_range() == "8.1 m");
  w.dispatch_pointer_move(hits.at("Station"));
  w.dispatch_pointer_button(MouseButton::left, false, hits.at("Station"));
  w.draw_frame();
  CHECK(!w.input_state().pointer_captured && matches("") && mounted(w) && !e.can_undo());
  CHECK(e.copy_table_range() == "Station\tDepth\nEast pier\t3.4 m\nSouth buoy\t8.1 m");
  key(w, 'B', ctrl);
  CHECK(matches("**") && mounted(w) && e.revision() == revision + 1);
  key(w, 'F', ctrl);
  CHECK(workspace.windows.size() == 2);
  auto child = app.window(workspace.windows.rbegin()->second).value();
  child.draw_frame();
  CHECK(matches("**") && mounted(child));
  key(w, 'Z', ctrl);
  key(w, 'I', ctrl);
  CHECK(matches("**") && e.revision() == revision + 1 && !e.can_redo());
  key(child, 'I', ctrl);
  CHECK(matches("***") && mounted(child) && e.revision() == revision + 2);
  key(child, 'Z', ctrl);
  CHECK(matches("**") && mounted(child) && e.can_redo());
  const auto history = e.history_bytes();
  key(child, 'M', ctrl);
  w.draw_frame();
  CHECK(!child.active() && workspace.windows.size() == 1 && matches("**") && mounted(w));

  // Neither the old window nor a different active group may take the
  // rectangle's shortcuts or clear the floating window's redo branch.
  key(w, '3', ctrl);
  CHECK(!panels.owner(notes).value && panels.ready(table));
  key(w, 'Y', ctrl);
  key(w, 'B', ctrl);
  key(w, 'Z', ctrl);
  CHECK(matches("**") && e.can_redo() && e.revision() == revision + 3);
  key(w, '4', ctrl);
  CHECK(mounted(w) && matches("**") && e.history_bytes() == history);
  key(w, 'Y', ctrl);
  CHECK(matches("***") && mounted(w) && !e.can_redo());
  key(w, 'Z', ctrl);
  CHECK(matches("**"));
  key(w, 'Z', ctrl);
  CHECK(matches("") && !e.can_undo() && e.can_redo());
  key(w, 'X', both);
  CHECK(matches("~~") && mounted(w) && !e.can_redo() && app.read_from_clipboard() == "untouched");
  key(w, 'Z', ctrl);
  CHECK(doc.source() == initial && matches("") && mounted(w) && !e.can_undo() && e.revision() == revision + 8);
  return 0;
}
