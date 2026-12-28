// Exercise the actual Studio shortcut routing with simulated windows and keys.
#include "../../examples/studio/panels.hpp"
#include "../../examples/dock/workspace.hpp"
#include "cgpui/markdown/inline.hpp"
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
  constexpr KeyboardModifiers both{.shift = true, .control = true};
  constexpr Text title = "North Sound  /  Tide survey";
  Panels panels({});
  lab::dock::Workspace workspace(lab::dock::native_desktop(), &panels);
  TestApp app;
  FrameObserver observer(app);
  auto w = app.open_window(WindowOptions{}.size(1200, 690), lab::dock::make_workspace(workspace));
  w.draw_frame();
  const auto key = [](const TestAppWindow& win, unsigned code, KeyboardModifiers mods = {}) {
    win.dispatch_keystroke({.key_code = code, .modifiers = mods});
    if (win.active()) win.draw_frame();
  };
  key(w, '4', ctrl);
  auto& notebook = panels.notebook.workspace;
  auto& editor = notebook.editor();
  const auto& doc = editor.document();
  const std::string initial(doc.source());
  CHECK(doc.blocks().size() == 10'000 && initial.starts_with("# North Sound  /  Tide survey\nDawn watch"));
  const auto tail = doc.blocks().back().id;
  const auto revision = editor.revision();
  const auto label = "Line 1 of " + std::to_string(doc.line_count()) + ": ";
  const auto mounted = [&](const TestAppWindow& win, bool rich) {
    const auto frame = observer.latest(win);
    if (!frame || !panels.ready(notes) || panels.owner(notes) != win.runtime_id() ||
        notebook.preview_active() != rich) return false;
    const auto source = std::ranges::find(frame->nodes, "Markdown source", &NodeSample::name);
    const auto preview = std::ranges::find(frame->nodes, "Markdown preview", &NodeSample::name);
    if (source == frame->nodes.end() || preview == frame->nodes.end()) return false;
    const auto focus = (rich ? preview : source)->element_id;
    return focus && focus == frame->input.keyboard_focus_element_owner &&
           source->value == label + std::string(doc.line(0)) && preview->value == label + std::string(title);
  };
  const auto matches = [&](Text expected) {
    return doc.source() == expected && doc.blocks().size() == 10'000 && doc.blocks().back().id == tail &&
           editor.head() == expected.find("North") && editor.anchor() == expected.find("Dawn") + 4;
  };
  const auto marked = [&](Text mark) {
    std::string result = "# ";
    result.append(mark).append(title).append(mark).append("\n").append(mark).append("Dawn").append(mark);
    result.append(initial, initial.find("Dawn") + 4);
    return result;
  };
  const auto bold = marked("**"), italic = marked("***");

  // Select backwards from Dawn to the first byte inside the heading.
  // Drive both endpoints via the focused preview, not Editor::select.
  CHECK(mounted(w, false) && app.write_to_clipboard("untouched"));
  key(w, 117);
  key(w, 40);
  for (int i = 0; i < 4; ++i) key(w, 39);
  key(w, 38, shift);
  key(w, 37, shift);
  key(w, 37, shift);
  CHECK(mounted(w, true) && matches(initial) && !editor.can_undo());
  key(w, 'B', ctrl);
  CHECK(matches(bold) && mounted(w, true) && editor.revision() == revision + 1);
  key(w, 'F', ctrl);
  CHECK(workspace.windows.size() == 2);
  auto child = app.window(workspace.windows.rbegin()->second).value();
  child.draw_frame();
  CHECK(mounted(child, true) && matches(bold));
  key(w, 'Z', ctrl);
  key(w, 'I', ctrl);
  CHECK(matches(bold) && editor.revision() == revision + 1 && !editor.can_redo());
  key(child, 'I', ctrl);
  CHECK(matches(italic) && mounted(child, true) && editor.revision() == revision + 2);
  key(child, 117);
  key(child, 'X', both);

  // Either nesting order is valid, but each selected fragment must be
  // a single run carrying all three styles. Do not absorb the paragraph tail.
  const auto styled = [](Text raw, Text word) {
    const auto spans = cgpui::markdown::parse_inline(raw);
    return spans.size() == 1 && spans[0].bold && spans[0].italic && spans[0].strike &&
           spans[0].begin == 5 && spans[0].end == 5 + word.size() && raw.size() == 10 + word.size() &&
           raw.substr(5, word.size()) == word;
  };
  const std::string strike(doc.source());
  CHECK(mounted(child, false) && matches(strike) && editor.revision() == revision + 3);
  CHECK(doc.line(0).starts_with("# ") && styled(doc.line(0).substr(2), title));
  CHECK(strike.at(doc.line(0).size()) == '\n');
  CHECK(styled(doc.line(1).substr(0, 14), "Dawn") && strike.size() == initial.size() + 20);
  CHECK(strike.ends_with(Text(initial).substr(initial.find("Dawn") + 4)));
  CHECK(app.read_from_clipboard() == "untouched");
  key(child, 'Z', ctrl);
  CHECK(matches(italic) && editor.can_redo());
  const auto history = editor.history_bytes();
  key(child, 'M', ctrl);
  w.draw_frame();
  CHECK(!child.active() && workspace.windows.size() == 1 && mounted(w, false) && matches(italic));

  // Both the selection and redo branch must survive an unrelated active
  // group. Unmounted Notes may not consume any history or styling shortcuts.
  key(w, '3', ctrl);
  CHECK(!panels.owner(notes).value && panels.ready(table));
  key(w, 'Y', ctrl);
  key(w, 'B', ctrl);
  key(w, 'Z', ctrl);
  CHECK(matches(italic) && editor.can_redo() && editor.revision() == revision + 4);
  key(w, '4', ctrl);
  CHECK(mounted(w, false) && matches(italic) && editor.history_bytes() == history);
  key(w, 117);
  key(w, 'Y', ctrl);
  CHECK(mounted(w, true) && matches(strike) && !editor.can_redo());
  key(w, 'Z', ctrl);
  CHECK(matches(italic));
  key(w, 'Z', ctrl);
  CHECK(matches(bold));
  key(w, 'Z', ctrl);
  CHECK(matches(initial) && mounted(w, true) && !editor.can_undo() && editor.can_redo());
  CHECK(editor.revision() == revision + 8 && app.read_from_clipboard() == "untouched");
  return 0;
}
