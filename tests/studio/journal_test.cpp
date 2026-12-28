#include "../../examples/studio/panels.hpp"
#include "../../examples/dock/workspace.hpp"
#include "cgpui/ui/test_app.hpp"

#include <iostream>
#include <string>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using namespace lab::studio;
  Panels panels({});
  lab::dock::Workspace workspace(lab::dock::native_desktop(), &panels);
  TestApp app;
  auto w = app.open_window(WindowOptions{}.size(1200, 690), lab::dock::make_workspace(workspace));
  w.draw_frame();
  const auto key = [&](unsigned code) {
    w.dispatch_keystroke({.key_code = code, .modifiers = {.control = true}});
    w.draw_frame();
  };
  const auto click = [&](Rect r) {
    const Point p{r.origin.x + r.size.width / 2, r.origin.y + r.size.height / 2};
    w.dispatch_pointer_button(MouseButton::left, true, p);
    w.dispatch_pointer_button(MouseButton::left, false, p);
    w.draw_frame();
  };
  auto& picker = panels.calendar;
  auto& notebook = panels.notebook.workspace;
  auto& editor = notebook.editor();
  const auto preedit = ImeComposition{.text = "hai"};
  const auto commit = ImeComposition{.phase = ImeCompositionPhase::commit, .text = "海"};
  key('7');
  CHECK(panels.ready(dates) && panels.ready(notes) && picker.field_rect());
  click(*picker.field_rect());
  CHECK(w.dispatch_platform_event(preedit));
  key(9);
  CHECK(w.dispatch_platform_event(commit) && !editor.can_undo());
  CHECK(w.dispatch_platform_event(preedit) && notebook.composing());
  click(*picker.field_rect());
  CHECK(!notebook.composing() && w.dispatch_platform_event(TextInput{"2"}));
  CHECK(w.dispatch_platform_event(ImeDeleteSurroundingText{.before_length = 1}) && picker.draft() == "2");
  CHECK(w.dispatch_platform_event(commit) && picker.draft() == "2");
  w.dispatch_keystroke({.key_code = 8});
  CHECK(picker.draft().empty());
  key(9);
  CHECK(w.dispatch_platform_event(preedit) && notebook.composing());
  key('F');
  CHECK(workspace.windows.size() == 2 && !notebook.composing());
  auto editor_window = app.window(workspace.windows.rbegin()->second).value();
  editor_window.draw_frame();
  CHECK(panels.owner(notes) == editor_window.runtime_id());
  // A direct commit without a fresh preedit belongs to the new window.
  CHECK(editor_window.dispatch_platform_event(commit));
  CHECK(editor.document().source().starts_with("海") && editor.can_undo());
  click(*picker.field_rect());
  CHECK(w.dispatch_platform_event(commit) && picker.draft().empty());
  click(*picker.day_rect({2024, 2, 28}));
  click(*picker.day_rect({2024, 2, 29}));
  CHECK(picker.value() == DateRange{{2024, 2, 28}, {2024, 2, 29}});
  key('3');
  CHECK(!editor_window.active() && !panels.owner(dates).value);
  key('7');
  CHECK(picker.value() == DateRange{{2024, 2, 28}, {2024, 2, 29}});
  CHECK(editor.document().source().starts_with("海"));
  click(*picker.field_rect());
  key(9);
  key('Z');
  CHECK(!editor.can_undo());

  // Dock keeps Ctrl+Enter. Batch task editing has its own shortcut;
  // moving the panel must not reset its directed selection or history.
  const auto& doc = editor.document();
  const std::string original(doc.source());
  CHECK(editor.select(doc.line_start(8), doc.line_start(6) + 6));
  w.dispatch_keystroke({.key_code = 117});
  w.draw_frame();
  CHECK(notebook.preview_active());
  key('J');
  key('K');
  w.dispatch_keystroke({.key_code = 'T', .modifiers = {.shift = true, .control = true}});
  w.draw_frame();
  CHECK(doc.line(6).starts_with(">   - [ ] Check") && doc.line(7).starts_with(">   - [x] Photograph"));
  CHECK(workspace.windows.size() == 1 && !workspace.session.layout().windows.at(dock_main).maximized);
  CHECK(editor.head() == doc.line_start(6) + 10 && editor.anchor() == doc.line_start(8));
  key('F');
  CHECK(workspace.windows.size() == 2);
  auto child = app.window(workspace.windows.rbegin()->second).value();
  child.draw_frame();
  CHECK(panels.owner(notes) == child.runtime_id());
  CHECK(notebook.preview_active() && editor.head() == doc.line_start(6) + 10);
  child.dispatch_keystroke({.key_code = 117});
  for (int i = 0; i < 3; ++i)
    child.dispatch_keystroke({.key_code = 'Z', .modifiers = {.control = true}});
  child.draw_frame();
  CHECK(!notebook.preview_active() && !editor.can_undo() && doc.source() == original);
  CHECK(editor.head() == doc.line_start(6) + 6 && editor.anchor() == doc.line_start(8));

  // Fence the same directed selection in floating Notes. Ctrl+Shift+G
  // edits in preview; Ctrl+Shift+M must still move the tab, not the text.
  const auto anchor = editor.anchor(), head = editor.head();
  constexpr KeyboardModifiers both{.shift = true, .control = true};
  child.dispatch_keystroke({.key_code = 117});
  child.draw_frame();
  CHECK(notebook.preview_active());
  child.dispatch_keystroke({.key_code = 'G', .modifiers = both});
  child.draw_frame();
  CHECK(workspace.windows.size() == 2 && panels.owner(notes) == child.runtime_id());
  CHECK(doc.line(6) == "```" && doc.line(9) == "```" && editor.can_undo());
  CHECK(editor.anchor() == anchor + 4 && editor.head() == head + 4);
  CHECK(doc.source().substr(editor.head(), anchor - head) == original.substr(head, anchor - head));
  child.dispatch_keystroke({.key_code = 117});
  child.draw_frame();
  CHECK(!notebook.preview_active());
  child.dispatch_keystroke({.key_code = 'Z', .modifiers = {.control = true}});
  child.draw_frame();
  CHECK(doc.source() == original && !editor.can_undo() && editor.can_redo());
  CHECK(editor.anchor() == anchor && editor.head() == head);
  // Selecting the link path in a floating preview does not follow it or
  // consume the fence's redo branch. Move the same range with the tab.
  constexpr std::string_view url = "charts/tide.md";
  const auto label = original.find("tide chart"), path = original.find(url);
  CHECK(label != std::string::npos && path != std::string::npos && editor.select(label, label));
  child.dispatch_keystroke({.key_code = 117});
  child.draw_frame();
  CHECK(notebook.preview_has_destination() && notebook.preview_has_label());
  child.dispatch_keystroke({.key_code = 'N', .modifiers = both});
  child.draw_frame();
  CHECK(notebook.preview_active() && editor.anchor() == label && editor.head() == label + 10);
  CHECK(panels.owner(notes) == child.runtime_id() && editor.can_redo());
  child.dispatch_keystroke({.key_code = 'P', .modifiers = both});
  child.draw_frame();
  CHECK(!notebook.preview_active() && editor.anchor() == path && editor.head() == path + url.size());
  CHECK(panels.owner(notes) == child.runtime_id() && editor.can_redo());
  child.dispatch_keystroke({.key_code = 117});
  child.draw_frame();
  child.dispatch_keystroke({.key_code = 'M', .modifiers = both});
  w.draw_frame();
  CHECK(!child.active() && workspace.windows.size() == 1 && panels.owner(notes) == w.runtime_id());
  CHECK(editor.anchor() == path && editor.head() == path + url.size() && notebook.preview_active());
  CHECK(doc.source() == original && !editor.can_undo() && editor.can_redo());
  CHECK(picker.value() == DateRange{{2024, 2, 28}, {2024, 2, 29}});

  // Change the title and the opening paragraph in floating Notes. Move
  // the edit back to the journal and undo it there as a single operation.
  key('F');
  CHECK(workspace.windows.size() == 2);
  auto floating = app.window(workspace.windows.rbegin()->second).value();
  floating.draw_frame();
  CHECK(panels.owner(notes) == floating.runtime_id() && notebook.preview_active());
  const auto title = original.find("Sound"), end = doc.line_start(2);
  CHECK(editor.select(end, title));
  auto headings = original;
  headings.insert(doc.line_start(1), "## ");
  headings.insert(0, "#");
  floating.dispatch_keystroke({.key_code = 'H', .modifiers = both});
  floating.draw_frame();
  CHECK(!notebook.search_open() && doc.source() == headings && !editor.can_redo());
  CHECK(editor.anchor() == end + 4 && editor.head() == title + 1);
  floating.dispatch_keystroke({.key_code = 'M', .modifiers = both});
  w.draw_frame();
  CHECK(!floating.active() && panels.owner(notes) == w.runtime_id() && notebook.preview_active());
  CHECK(doc.source() == headings && editor.anchor() == end + 4 && editor.head() == title + 1);
  key('Z');
  CHECK(doc.source() == original && !editor.can_undo() && editor.can_redo());
  CHECK(editor.anchor() == end && editor.head() == title);
  CHECK(picker.value() == DateRange{{2024, 2, 28}, {2024, 2, 29}});

  // Compose three inline styles in floating Notes. Ctrl+Shift+X must
  // not cut the selection; each edit must undo separately after docking.
  key('F');
  CHECK(workspace.windows.size() == 2);
  auto styled = app.window(workspace.windows.rbegin()->second).value();
  styled.draw_frame();
  CHECK(panels.owner(notes) == styled.runtime_id() && notebook.preview_active());
  const auto dawn = original.find("Dawn");
  CHECK(dawn != std::string::npos && editor.select(dawn + 4, dawn));
  CHECK(app.write_to_clipboard("untouched"));
  const auto format = [&](unsigned code, bool shift = false) {
    styled.dispatch_keystroke({.key_code = code, .modifiers = {.shift = shift, .control = true}});
    styled.draw_frame();
  };
  const auto matches = [&](std::string_view word, std::size_t offset) {
    auto expected = original;
    expected.replace(dawn, 4, word);
    return doc.source() == expected && editor.head() == dawn + offset && editor.anchor() == dawn + offset + 4;
  };
  format('B');
  CHECK(matches("**Dawn**", 2) && !editor.can_redo());
  format('I');
  CHECK(matches("***Dawn***", 3));
  format('X', true);
  CHECK(matches("***~~Dawn~~***", 5) && app.read_from_clipboard() == "untouched");
  styled.dispatch_keystroke({.key_code = 'M', .modifiers = both});
  w.draw_frame();
  CHECK(!styled.active() && panels.owner(notes) == w.runtime_id() && notebook.preview_active());
  CHECK(matches("***~~Dawn~~***", 5));
  key('Z');
  CHECK(matches("***Dawn***", 3));
  key('Z');
  CHECK(matches("**Dawn**", 2));
  key('Z');
  CHECK(matches("Dawn", 0) && !editor.can_undo() && editor.can_redo());
  CHECK(app.read_from_clipboard() == "untouched");
  CHECK(picker.value() == DateRange{{2024, 2, 28}, {2024, 2, 29}});
}
