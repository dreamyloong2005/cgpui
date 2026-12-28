// Enter and history go through the Studio router, not direct editor calls.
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
  auto main_window = app.open_window(WindowOptions{}.size(1320, 740), lab::dock::make_workspace(workspace));
  main_window.draw_frame();
  const auto key = [](const TestAppWindow& win, unsigned code, KeyboardModifiers mods = {}) {
    win.dispatch_keystroke({.key_code = code, .modifiers = mods});
    if (win.active()) win.draw_frame();
  };
  key(main_window, '4', ctrl);
  auto& notebook = panels.notebook.workspace;
  auto& e = notebook.editor();
  const auto& doc = e.document();
  const std::string original(doc.source());
  constexpr Text old = "- [x] Check the [tide chart](charts/tide.md)";
  constexpr Text first = "- [x] Check the [tide c](charts/tide.md)";
  constexpr Text second = "- [ ] [t](charts/tide.md)";
  CHECK(doc.blocks().size() == 10'000 && doc.line(6) == old && app.write_to_clipboard("untouched"));
  const auto start = doc.line_start(6), lines = doc.line_count();
  const auto tail = doc.blocks().back().id, revision = e.revision();
  const auto split = original.substr(0, start) + std::string(first) + "\n" + std::string(second) +
                     original.substr(start + old.size());
  const auto right = start + first.size() + 1 + second.find("t]");
  const auto last = start + old.find("t]");
  const auto selection = [&] { return e.anchor() == last && e.head() == last - 3; };
  const auto mounted = [&](const TestAppWindow& win, bool edited, bool rich = true) {
    const auto frame = observer.latest(win);
    if (!frame || !panels.ready(notes) || panels.owner(notes) != win.runtime_id() ||
        notebook.preview_active() != rich || doc.blocks().empty() || doc.blocks().back().id != tail) return false;
    const auto s = std::ranges::find(frame->nodes, "Markdown source", &NodeSample::name);
    const auto p = std::ranges::find(frame->nodes, "Markdown preview", &NodeSample::name);
    if (s == frame->nodes.end() || p == frame->nodes.end()) return false;
    const auto focus = (rich ? p : s)->element_id;
    if (!focus || focus != frame->input.keyboard_focus_element_owner) return false;
    const auto label = "Line " + std::to_string(edited ? 8 : 7) + " of " + std::to_string(lines + edited) + ": ";
    return doc.source() == (edited ? split : original) && doc.blocks().size() == 10'000U + edited &&
           doc.line_count() == lines + edited && doc.line(6) == (edited ? first : old) &&
           s->value == label + std::string(edited ? second : old) &&
           p->value == label + (edited ? "☐ t" : "☑ Check the tide chart") &&
           (edited ? e.head() == right && e.anchor() == right : selection());
  };

  // The original focus is a backwards "har" selection inside the label.
  key(main_window, 117);
  for (int i = 0; i < 6; ++i) key(main_window, 40);
  key(main_window, 35);
  key(main_window, 37);
  for (int i = 0; i < 3; ++i) key(main_window, 37, shift);
  CHECK(mounted(main_window, false) && !e.can_undo());
  key(main_window, 'F', ctrl);
  CHECK(workspace.windows.size() == 2);
  auto child = app.window(workspace.windows.rbegin()->second).value();
  child.draw_frame();
  CHECK(mounted(child, false));
  key(main_window, 13);
  CHECK(selection() && e.revision() == revision && doc.source() == original);
  key(child, 13);
  CHECK(mounted(child, true) && e.revision() == revision + 1 && !e.can_redo());
  const auto cost = Text("har").size() + Text("](charts/tide.md)\n- [ ] [").size();
  CHECK(e.history_bytes() == cost && notebook.preview_has_destination());

  // The new task is independently editable. Its IME commit must not
  // modify the first link or either copy of the URL.
  CHECK(child.dispatch_platform_event(ImeComposition{.text = "hai"}) && notebook.composing());
  key(child, 13);
  CHECK(doc.source() == split && notebook.composing() && e.revision() == revision + 1);
  CHECK(child.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "海"}));
  CHECK(!notebook.composing() && doc.source() == split.substr(0, right) + "海" + split.substr(right));
  CHECK(e.revision() == revision + 2 && e.history_bytes() == cost + Text("海").size());
  key(child, 'Z', ctrl);
  CHECK(mounted(child, true) && e.can_redo());
  key(child, 117);
  key(child, 'Z', ctrl);
  CHECK(mounted(child, false, false) && !e.can_undo() && e.revision() == revision + 4);

  // Reattach while the raw pane owns both the selection and redo branch.
  key(child, 'M', ctrl);
  main_window.draw_frame();
  CHECK(!child.active() && workspace.windows.size() == 1 && mounted(main_window, false, false));
  key(main_window, '3', ctrl);
  CHECK(!panels.owner(notes).value && panels.ready(table));
  key(main_window, 13);
  key(main_window, 'Y', ctrl);
  CHECK(selection() && doc.source() == original && e.revision() == revision + 4);
  key(main_window, '4', ctrl);
  CHECK(mounted(main_window, false, false));
  key(main_window, 117);
  key(main_window, 'Y', ctrl);
  CHECK(mounted(main_window, true) && e.can_redo());
  key(main_window, 'Y', ctrl);
  CHECK(doc.line(7) == "- [ ] [海t](charts/tide.md)" && !e.can_redo());
  key(main_window, 'Z', ctrl);
  CHECK(mounted(main_window, true));
  key(main_window, 'Z', ctrl);
  CHECK(mounted(main_window, false) && !e.can_undo() && e.can_redo());
  CHECK(e.revision() == revision + 8 && app.read_from_clipboard() == "untouched");
  return 0;
}
