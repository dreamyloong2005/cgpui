// Dock changes routing IDs on maximize and restore. TestApp verifies the
// recipient of the next edit, not the native keyboard or the system IME.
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
  Panels panels({});
  lab::dock::Workspace workspace(lab::dock::native_desktop(), &panels);
  TestApp app;
  FrameObserver observer(app);
  auto w = app.open_window(WindowOptions{}.size(1200, 690), lab::dock::make_workspace(workspace));
  const auto key = [&](unsigned code, bool ctrl = true) {
    w.dispatch_keystroke({.key_code = code, .modifiers = {.control = ctrl}});
    w.draw_frame();
  };
  const auto focused = [&](std::string_view name) {
    const auto frame = observer.latest(w);
    const auto owner = w.input_state().keyboard_focus_element_owner;
    return frame && owner && std::ranges::any_of(frame->nodes, [&](const NodeSample& node) {
      return node.name == name && node.focusable && node.element_id == owner;
    });
  };
  const auto toggle = [&](bool maximize, std::string_view name) {
    key(13);
    return workspace.session.layout().windows.at(dock_main).maximized == maximize && focused(name);
  };
  w.dispatch_window_focus(true);
  w.draw_frame();
  w.simulate_resize({2400, 1380}, {2});
  key('7');
  auto& picker = panels.calendar;
  CHECK(panels.ready(dates) && panels.ready(notes));
  for (unsigned i : {0, 1}) {
    const auto area = picker.field_rect(i);
    CHECK(area);
    const auto [p, size] = *area;
    const Point at{p.x + size.width / 2, p.y + size.height / 2};
    w.dispatch_pointer_button(MouseButton::left, true, at);
    w.dispatch_pointer_button(MouseButton::left, false, at);
    w.draw_frame();
    const auto name = i ? "End date" : "Start date";
    CHECK(focused(name) && w.dispatch_platform_event(ImeComposition{.text = "2"}));
    CHECK(toggle(true, name) && !panels.ready(notes));
    CHECK(toggle(false, name) && panels.ready(notes));
    CHECK(w.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "2"}));
    CHECK(picker.draft(i) == "2");
    key(8, false);
    CHECK(picker.draft(i).empty());
  }

  auto& notebook = panels.notebook.workspace;
  const auto& editor = notebook.editor();
  const std::string original(editor.document().source());
  // The calendar disappears before Notes reaches its own minimum size.
  // There is no Dock command here, but the four earlier stable IDs vanish.
  key(9);
  CHECK(focused("Markdown source"));
  key(114, false);
  CHECK(focused("Markdown find"));
  w.simulate_resize({2400, 760}, {2});
  w.draw_frame();
  CHECK(!panels.ready(dates) && panels.ready(notes) && focused("Markdown find"));
  CHECK(w.dispatch_platform_event(TextInput{"Sound"}));
  w.simulate_resize({2400, 1380}, {2});
  w.draw_frame();
  CHECK(panels.ready(dates) && focused("Markdown find"));
  CHECK(!editor.can_undo() && editor.document().source() == original);
  key(27, false);

  // A click and a Dock command can arrive before the next render. The
  // click selected the field, not the calendar or the group's tab strip.
  const auto [p, size] = picker.field_rect(1).value();
  const Point at{p.x + size.width / 2, p.y + size.height / 2};
  w.dispatch_pointer_button(MouseButton::left, true, at);
  w.dispatch_pointer_button(MouseButton::left, false, at);
  CHECK(toggle(true, "End date"));
  CHECK(w.dispatch_platform_event(TextInput{"2"}) && picker.draft(1) == "2");
  CHECK(toggle(false, "End date"));
  key(27, false);

  // Focus can change before the next render. Deliver an old IME result
  // in the same update batch, with no intervening tree installation.
  CHECK(w.dispatch_platform_event(ImeComposition{.text = "ling"}));
  w.draw_frame();
  const auto frame = observer.latest(w);
  CHECK(frame);
  const auto source = std::ranges::find(frame->nodes, "Markdown source", &NodeSample::name);
  CHECK(source != frame->nodes.end() && source->element_id);
  const auto before = w.render_snapshot().present_count;
  bool sent = false;
  workspace.runtime->batch_updates([&](const ViewContext&) {
    w.focus(*source->element_id);
    if (w.input_state().keyboard_focus_element_owner == source->element_id &&
        w.render_snapshot().present_count == before)
      sent = w.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "0"});
  });
  CHECK(sent && editor.document().source() == original && !editor.can_undo() && picker.draft(1).empty());
  CHECK(w.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "新"}));
  CHECK(editor.can_undo() && editor.document().source() != original);
  key('Z');
  CHECK(editor.document().source() == original && !editor.can_undo());

  key('8');
  key(117, false); // F6: preview
  CHECK(focused("Markdown preview"));
  key(114, false); // F3: find
  CHECK(notebook.search_open() && focused("Markdown find"));
  CHECK(toggle(true, "Markdown find") && !panels.ready(plot));
  CHECK(w.dispatch_platform_event(TextInput{"North Sound"}));
  CHECK(toggle(false, "Markdown find") && panels.ready(plot));
  key(13, false);
  CHECK(editor.anchor() == 2 && editor.head() == 13);
  key('H');
  CHECK(focused("Markdown replacement"));
  CHECK(toggle(true, "Markdown replacement"));
  CHECK(w.dispatch_platform_event(ImeComposition{.text = "hai"}) && notebook.composing());
  CHECK(toggle(false, "Markdown replacement") && notebook.composing());
  CHECK(w.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "海"}));
  CHECK(!notebook.composing() && !editor.can_undo() && editor.document().source() == original);
  key(27, false);
  CHECK(!notebook.search_open() && focused("Markdown preview"));
  CHECK(toggle(true, "Markdown preview") && toggle(false, "Markdown preview"));
  key(9);
  CHECK(focused("Chart"));
  CHECK(toggle(true, "Chart") && toggle(false, "Chart"));
  return 0;
}
