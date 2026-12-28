#include "../../examples/studio/panels.hpp"
#include "../../examples/dock/workspace.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <iostream>
#include <string>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using namespace lab::studio;
  Panels panels({});
  lab::dock::Workspace workspace(lab::dock::native_desktop(), &panels);
  TestApp app;
  FrameObserver observer(app);
  auto w = app.open_window(WindowOptions{}.size(1200, 690), lab::dock::make_workspace(workspace));
  w.dispatch_window_focus(true);
  w.draw_frame();
  w.dispatch_keystroke({.key_code = '7', .modifiers = {.control = true}});
  w.draw_frame();
  auto& editor = panels.notebook.workspace.editor();
  const std::string original(editor.document().source());
  // Leave an editable caret in the heading, not on its Markdown prefix.
  CHECK(original.starts_with("# North") && editor.select(4, 4));
  const auto& picker = panels.calendar;
  const auto& layout = workspace.session.layout();
  const auto resize = [&](float height) {
    w.simulate_resize({2400, height}, {2});
    w.draw_frame();
  };
  resize(1380);
  for (unsigned i : {0, 1}) {
    const auto [p, size] = picker.field_rect(i).value();
    const Point at{p.x + size.width / 2, p.y + size.height / 2};
    w.dispatch_pointer_button(MouseButton::left, true, at);
    w.dispatch_pointer_button(MouseButton::left, false, at);
    w.draw_frame();
    CHECK(w.dispatch_platform_event(TextInput{"2"}) && picker.draft(i) == "2");
    CHECK(w.dispatch_platform_event(ImeComposition{.text = "ling"}));

    // The preview can inherit the old numeric ID of the start field.
    // The missing editor must not send text or a late commit to Notes.
    resize(760);
    CHECK(!panels.ready(dates) && panels.ready(notes));
    CHECK(w.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "0"}));
    (void)w.dispatch_platform_event(TextInput{"X"});
    w.draw_frame();
    CHECK(editor.document().source() == original && !editor.can_undo());
    CHECK(!panels.notebook.workspace.preview_active());
    CHECK(picker.draft(i) == "2" && editor.head() == 4);
    CHECK(layout.windows.at(dock_main).focus == layout.group_of(dates));
    const auto owner = w.input_state().keyboard_focus_element_owner;
    const auto frame = observer.latest(w);
    CHECK(owner && frame && std::ranges::any_of(frame->nodes, [&](const NodeSample& node) {
      return node.element_id == owner && node.role == AccessibilityRole::tab_list &&
             node.bounds && node.bounds->origin.x < 1;
    }));
    resize(1380);
    CHECK(panels.ready(dates) && panels.ready(notes));
    CHECK(picker.draft(i) == "2" && editor.document().source() == original);
  }

  // The divider, not the calendar, owns both halves of a keyboard
  // resize. Restoring a pane must not steal the next arrow key.
  const auto frame = observer.latest(w);
  CHECK(frame);
  const auto separator = std::ranges::find(frame->nodes, AccessibilityRole::separator, &NodeSample::role);
  CHECK(separator != frame->nodes.end() && separator->element_id);
  const auto divider = *separator->element_id;
  w.focus(divider);
  w.draw_frame();
  const auto cursor = picker.cursor();
  const auto width = [&] {
    return w.root_view_as<lab::dock::Scene>()->host.panes().front().content.size.width;
  };
  w.dispatch_keystroke({.key_code = 36});
  w.draw_frame();
  CHECK(!panels.ready(dates) && w.input_state().keyboard_focus_element_owner == divider);
  for (int step = 0; step < 4; ++step) {
    const auto before = width();
    w.dispatch_keystroke({.key_code = 39, .modifiers = {.shift = true}});
    w.draw_frame();
    CHECK(width() > before && w.input_state().keyboard_focus_element_owner == divider);
  }
  CHECK(panels.ready(dates) && picker.cursor() == cursor);
  return 0;
}
