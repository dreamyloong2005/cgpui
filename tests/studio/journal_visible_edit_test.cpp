// Simulated mounted windows, with all cursor motion routed through Studio.
#include "../../examples/studio/panels.hpp"
#include "../../examples/dock/workspace.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using namespace lab::studio;
  using Text = std::string_view;
  constexpr KeyboardModifiers ctrl{.control = true}, shift{.shift = true};
  Panels panels({});
  lab::dock::Workspace workspace(lab::dock::native_desktop(), &panels);
  TestApp app;
  FrameObserver observer(app);
  auto w = app.open_window(WindowOptions{}.size(1320, 740), lab::dock::make_workspace(workspace));
  w.draw_frame();
  const auto key = [](const TestAppWindow& win, unsigned code, KeyboardModifiers mods = {}) {
    win.dispatch_keystroke({.key_code = code, .modifiers = mods});
    if (win.active()) win.draw_frame();
  };
  key(w, '4', ctrl);
  auto& notebook = panels.notebook.workspace;
  auto& e = notebook.editor();
  const auto& doc = e.document();
  const std::string original(doc.source());
  CHECK(doc.blocks().size() == 10'000 && doc.line(6) == "- [x] Check the [tide chart](charts/tide.md)");
  const auto tail = doc.blocks().back().id;
  const auto revision = e.revision();
  const auto label = "Line 7 of " + std::to_string(doc.line_count()) + ": ";
  const auto from = doc.line_start(6), end = from + doc.line(6).size();
  const auto prefix = original.substr(0, from), suffix = original.substr(end);
  const auto last = original.find("t](charts/tide.md)", from);
  CHECK(last != std::string::npos && app.write_to_clipboard("untouched"));
  const auto mounted = [&](const TestAppWindow& win, Text word, bool rich = true) {
    const auto frame = observer.latest(win);
    if (!frame || panels.owner(notes) != win.runtime_id() || !panels.ready(notes) ||
        notebook.preview_active() != rich) return false;
    const auto s = std::ranges::find(frame->nodes, "Markdown source", &NodeSample::name);
    const auto p = std::ranges::find(frame->nodes, "Markdown preview", &NodeSample::name);
    if (s == frame->nodes.end() || p == frame->nodes.end()) return false;
    const auto focus = (rich ? p : s)->element_id;
    const auto raw = "- [x] Check the [tide " + std::string(word) + "](charts/tide.md)";
    return focus && focus == frame->input.keyboard_focus_element_owner &&
           s->value == label + raw && p->value == label + "☑ Check the tide " + std::string(word) &&
           doc.source() == prefix + raw + suffix && doc.blocks().size() == 10'000 && doc.blocks().back().id == tail;
  };
  const auto reverse = [&] { return e.anchor() == last && e.head() == last - 3; };

  key(w, 117);
  for (int i = 0; i < 6; ++i) key(w, 40);
  key(w, 35);
  CHECK(mounted(w, "chart") && e.head() == end && e.anchor() == end);
  // Backspace at the physical end of this task must skip the entire URL,
  // not leave the destination without a closing parenthesis.
  key(w, 8);
  CHECK(mounted(w, "char") && e.history_bytes() == 1 && e.revision() == revision + 1);
  key(w, 'Z', ctrl);
  CHECK(mounted(w, "chart") && e.head() == end && !e.can_undo() && e.can_redo());
  key(w, 37);
  CHECK(e.head() == last && e.anchor() == last);
  for (int i = 0; i < 3; ++i) key(w, 37, shift);
  CHECK(reverse() && e.can_redo() && e.revision() == revision + 2);
  key(w, 'F', ctrl);
  CHECK(workspace.windows.size() == 2);
  auto child = app.window(workspace.windows.rbegin()->second).value();
  child.draw_frame();
  CHECK(mounted(child, "chart") && reverse());
  key(w, 39);
  key(w, 46);
  CHECK(reverse() && doc.source() == original && e.revision() == revision + 2);
  key(child, 46);
  CHECK(mounted(child, "ct") && e.anchor() == e.head() && !e.can_redo() && e.history_bytes() == 3);
  key(child, 'Z', ctrl);
  CHECK(mounted(child, "chart") && reverse() && e.can_redo() && !e.can_undo());
  key(child, 'M', ctrl);
  w.draw_frame();
  CHECK(!child.active() && workspace.windows.size() == 1 && mounted(w, "chart") && reverse());

  // A different active group cannot navigate the detached note or apply
  // the floating window's redo. Replay again after switching projections.
  key(w, '3', ctrl);
  CHECK(!panels.owner(notes).value && panels.ready(table));
  key(w, 37);
  key(w, 8);
  key(w, 'Y', ctrl);
  CHECK(reverse() && doc.source() == original && e.can_redo() && e.revision() == revision + 4);
  key(w, '4', ctrl);
  CHECK(mounted(w, "chart") && reverse());
  key(w, 'Y', ctrl);
  CHECK(mounted(w, "ct") && !e.can_redo());
  key(w, 117);
  key(w, 'Z', ctrl);
  CHECK(mounted(w, "chart", false) && reverse() && !e.can_undo() && e.can_redo());
  CHECK(e.revision() == revision + 6 && app.read_from_clipboard() == "untouched");
  return 0;
}
