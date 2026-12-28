// Cross-line rich replacement remains owned by the floating notebook pane.
#include "../../examples/studio/panels.hpp"
#include "../../examples/dock/workspace.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ << "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using namespace lab::studio;
  using Text = std::string_view;
  constexpr KeyboardModifiers ctrl{.control = true}, shift{.shift = true};
  Panels panels({});
  lab::dock::Workspace dock(lab::dock::native_desktop(), &panels);
  TestApp app;
  FrameObserver observer(app);
  auto main = app.open_window(WindowOptions{}.size(1320, 740), lab::dock::make_workspace(dock));
  main.draw_frame();
  const auto key = [](const TestAppWindow& win, unsigned code, KeyboardModifiers mods = {}) {
    win.dispatch_keystroke({.key_code = code, .modifiers = mods});
    if (win.active()) win.draw_frame();
  };
  key(main, '4', ctrl);
  auto& note = panels.notebook.workspace;
  auto& e = note.editor();
  const auto& doc = e.document();
  const std::string before(doc.source());
  CHECK(doc.blocks().size() == 10'000 && doc.line(1) == "Dawn watch at **Beacon Point** · 06:40 local");
  CHECK(doc.line(6) == "- [x] Check the [tide chart](charts/tide.md)");
  const auto tail = doc.blocks().back().id, lines = doc.line_count(), rev = e.revision();
  const auto a = before.find("con Point"), b = before.find("hart]");
  const auto after = before.substr(0, a) + "**港[" + before.substr(b);
  const auto erased = before.substr(0, a) + "**[" + before.substr(b);
  constexpr Text paragraph = "Dawn watch at Beacon Point · 06:40 local";
  constexpr Text merged = "Dawn watch at Bea港hart";
  const auto selected = [&] {
    return doc.source() == before && e.anchor() == b && e.head() == a && doc.line_count() == lines &&
           doc.blocks().size() == 10'000 && doc.blocks().back().id == tail;
  };
  const auto joined = [&](Text source) {
    return doc.source() == source && e.anchor() == source.find("[hart]") && e.head() == e.anchor() &&
           doc.line_count() == lines - 5 && doc.blocks().size() == 9'995 && doc.blocks().back().id == tail;
  };
  const auto owned = [&](const TestAppWindow& win, Text visible, bool rich = true) {
    const auto frame = observer.latest(win);
    if (!frame || !panels.ready(notes) || panels.owner(notes) != win.runtime_id() || note.preview_active() != rich)
      return false;
    const auto s = std::ranges::find(frame->nodes, "Markdown source", &NodeSample::name);
    const auto p = std::ranges::find(frame->nodes, "Markdown preview", &NodeSample::name);
    if (s == frame->nodes.end() || p == frame->nodes.end()) return false;
    const auto active = rich ? p : s;
    const auto label = "Line 2 of " + std::to_string(doc.line_count()) + ": ";
    return active->element_id && frame->input.keyboard_focus_element_owner == active->element_id &&
           s->value == label + std::string(doc.line(1)) && p->value == label + std::string(visible);
  };

  key(main, 'F', ctrl);
  CHECK(dock.windows.size() == 2);
  auto child = app.window(dock.windows.rbegin()->second).value();
  child.draw_frame();
  CHECK(!note.preview_active() && panels.owner(notes) == child.runtime_id());
  key(child, 117);
  for (int i = 0; i < 6; ++i) key(child, 40);
  key(child, 35);
  for (int i = 0; i < 4; ++i) key(child, 37);
  CHECK(e.anchor() == b && e.head() == b);
  for (int i = 0; i < 5; ++i) key(child, 38, shift);
  key(child, 36, shift);
  for (std::size_t i = 0; i < Text("Dawn watch at Bea").size(); ++i) key(child, 39, shift);
  CHECK(selected() && owned(child, paragraph) && !e.can_undo());
  key(main, 46);
  CHECK(selected() && e.revision() == rev);
  key(child, 46);
  CHECK(joined(erased) && owned(child, "Dawn watch at Beahart") && note.preview_has_destination());
  key(child, 'Z', ctrl);
  CHECK(selected() && owned(child, paragraph) && e.can_redo());
  CHECK(child.dispatch_platform_event(TextInput{.text = "港"}));
  child.draw_frame();
  CHECK(joined(after) && owned(child, merged) && !e.can_redo() && e.revision() == rev + 3);
  const auto bytes = e.history_bytes();
  key(child, 'M', ctrl);
  main.draw_frame();
  CHECK(!child.active() && dock.windows.size() == 1 && joined(after) && owned(main, merged));
  key(main, 'Z', ctrl);
  CHECK(selected() && owned(main, paragraph) && !e.can_undo() && e.can_redo());

  // Neither the old owner nor another active group may replay this edit.
  key(main, '3', ctrl);
  CHECK(!panels.owner(notes).value && panels.ready(table));
  key(main, 'Y', ctrl);
  CHECK(selected() && e.can_redo() && e.revision() == rev + 4 && e.history_bytes() == bytes);
  key(main, '4', ctrl);
  CHECK(selected() && owned(main, paragraph));
  key(main, 'Y', ctrl);
  CHECK(joined(after) && owned(main, merged) && note.preview_has_destination() && !e.can_redo());
  key(main, 117);
  key(main, 'Z', ctrl);
  CHECK(selected() && owned(main, paragraph, false) && !e.can_undo() && e.can_redo());
  CHECK(e.revision() == rev + 6 && e.history_bytes() == bytes);
  return 0;
}
