// The two surviving runs are in different notebook blocks. Move ownership
// both before the splice and before replaying it through Studio shortcuts.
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
  lab::dock::Workspace dock(lab::dock::native_desktop(), &panels);
  TestApp app;
  FrameObserver observer(app);
  auto main = app.open_window(WindowOptions{}.size(1320, 740), lab::dock::make_workspace(dock));
  main.draw_frame();
  const auto key = [](const TestAppWindow& window, unsigned code, KeyboardModifiers mods = {}) {
    window.dispatch_keystroke({.key_code = code, .modifiers = mods});
    if (window.active()) window.draw_frame();
  };
  key(main, '4', ctrl);
  auto& notebook = panels.notebook.workspace;
  auto& e = notebook.editor();
  const auto& doc = e.document();
  const std::string before(doc.source());
  CHECK(doc.blocks().size() == 10'000 && doc.line(1) == "Dawn watch at **Beacon Point** · 06:40 local");
  CHECK(doc.line(6) == "- [x] Check the [tide chart](charts/tide.md)");
  const auto tail = doc.blocks().back().id, rev = e.revision(), lines = doc.line_count();
  const auto a = before.find("con Point"), b = before.find("hart]");
  constexpr Text bridge = "**\n- [x] [";
  const auto after = before.substr(0, a) + std::string(bridge) + before.substr(b);
  const auto at = a + bridge.size();
  const auto selected = [&] {
    return e.anchor() == b && e.head() == a && doc.source() == before && doc.line_count() == lines &&
           doc.blocks().size() == 10'000 && doc.blocks().back().id == tail;
  };
  const auto cut = [&] {
    return e.anchor() == at && e.head() == at && doc.source() == after && doc.line_count() == lines - 4 &&
           doc.blocks().size() == 9'996 && doc.blocks().back().id == tail && doc.line(1) == "Dawn watch at **Bea**";
  };
  const auto focused = [&](const TestAppWindow& win, bool preview, Text visible) {
    const auto frame = observer.latest(win);
    if (!frame || !panels.ready(notes) || panels.owner(notes) != win.runtime_id() ||
        notebook.preview_active() != preview) return false;
    const auto s = std::ranges::find(frame->nodes, "Markdown source", &NodeSample::name);
    const auto p = std::ranges::find(frame->nodes, "Markdown preview", &NodeSample::name);
    if (s == frame->nodes.end() || p == frame->nodes.end()) return false;
    const auto focus = (preview ? p : s)->element_id;
    const auto row = doc.line_at(e.head());
    const auto label = "Line " + std::to_string(row + 1) + " of " + std::to_string(doc.line_count()) + ": ";
    return focus && focus == frame->input.keyboard_focus_element_owner &&
           s->value == label + std::string(doc.line(row)) && p->value == label + std::string(visible);
  };

  // Start inside the task label and extend backward past the heading,
  // blanks and quote, ending inside the bold run in the first paragraph.
  key(main, 117);
  for (int i = 0; i < 6; ++i) key(main, 40);
  key(main, 35);
  for (int i = 0; i < 4; ++i) key(main, 37);
  CHECK(e.anchor() == b && e.head() == b);
  for (int i = 0; i < 5; ++i) key(main, 38, shift);
  key(main, 36, shift);
  for (std::size_t i = 0; i < Text("Dawn watch at Bea").size(); ++i) key(main, 39, shift);
  constexpr Text paragraph = "Dawn watch at Beacon Point · 06:40 local";
  CHECK(selected() && focused(main, true, paragraph) && !e.can_undo());
  key(main, 'F', ctrl);
  CHECK(dock.windows.size() == 2);
  auto child = app.window(dock.windows.rbegin()->second).value();
  child.draw_frame();
  CHECK(selected() && focused(child, true, paragraph));
  key(main, 13);
  CHECK(selected() && e.revision() == rev);
  key(child, 13);
  CHECK(cut() && e.revision() == rev + 1 && focused(child, true, "☑ hart"));
  CHECK(notebook.preview_has_destination() && !e.can_redo());
  CHECK(child.dispatch_platform_event(TextInput{.text = "c"}));
  child.draw_frame();
  CHECK(doc.line(2) == "- [x] [chart](charts/tide.md)" && focused(child, true, "☑ chart"));
  const auto bytes = e.history_bytes();
  key(child, 117);
  key(child, 'Z', ctrl);
  CHECK(cut() && focused(child, false, "☑ hart"));
  key(child, 'M', ctrl);
  main.draw_frame();
  CHECK(!child.active() && dock.windows.size() == 1 && cut() && focused(main, false, "☑ hart"));
  key(main, 'Z', ctrl);
  CHECK(selected() && !e.can_undo() && e.can_redo() && focused(main, false, paragraph));

  key(main, '3', ctrl);
  CHECK(!panels.owner(notes).value && panels.ready(table));
  key(main, 'Y', ctrl);
  CHECK(selected() && e.revision() == rev + 4 && e.history_bytes() == bytes);
  key(main, '4', ctrl);
  key(main, 117);
  CHECK(selected() && focused(main, true, paragraph));
  key(main, 'Y', ctrl);
  CHECK(cut() && focused(main, true, "☑ hart") && e.can_redo());
  key(main, 'Y', ctrl);
  CHECK(doc.source() == after.substr(0, at) + "c" + after.substr(at) && focused(main, true, "☑ chart"));
  CHECK(e.head() == at + 1 && e.anchor() == e.head() && !e.can_redo());
  key(main, 'Z', ctrl);
  key(main, 'Z', ctrl);
  CHECK(selected() && e.revision() == rev + 8 && !e.can_undo() && e.can_redo());
  return 0;
}
