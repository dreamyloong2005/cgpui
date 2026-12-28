// Mounted Studio panes; simulated keyboard events, not native device input.
#include "../../examples/studio/panels.hpp"
#include "../../examples/dock/workspace.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <iostream>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using namespace lab::studio;
  constexpr std::string_view text = "אבג\nדהו";
  constexpr auto first = std::string_view("א").size();
  Panels panels({});
  auto& notebook = panels.notebook.workspace;
  auto& editor = notebook.editor();
  CHECK(editor.reset(text));
  const auto revision = editor.revision();
  const auto& chart = panels.signal.chart;
  lab::dock::Workspace workspace(lab::dock::native_desktop(), &panels);
  TestApp app;
  FrameObserver observer(app);
  auto window = app.open_window(WindowOptions{}.size(1320, 740), lab::dock::make_workspace(workspace));
  const auto key = [&](unsigned code, bool ctrl = false) {
    window.dispatch_keystroke({.key_code = code, .modifiers = {.control = ctrl}});
    window.draw_frame();
  };
  const auto focused = [&](Panel panel, std::string_view name) {
    const auto& layout = workspace.session.layout();
    const auto frame = observer.latest(window);
    if (!frame || !panels.ready(notes) || !panels.ready(plot) ||
        layout.windows.at(dock_main).focus != layout.group_of(panel)) return false;
    const auto item = std::ranges::find(frame->nodes, name, &NodeSample::name);
    return item != frame->nodes.end() && item->focusable && item->element_id &&
           item->element_id == frame->input.keyboard_focus_element_owner;
  };
  const auto caret = [&](std::size_t byte) {
    return editor.anchor() == byte && editor.head() == byte && editor.revision() == revision &&
           editor.document().source() == text && !editor.can_undo();
  };

  window.draw_frame();
  key('8', true); // Stream: Notes and Signal in separate Dock groups.
  CHECK(focused(notes, "Markdown source") && caret(0));
  key(9, true);
  CHECK(focused(plot, "Chart"));
  // A full-domain chart masks a misrouted pan. Leave room on both sides.
  const auto full = chart.viewport().visible();
  key(38);
  const auto zoom = chart.viewport().visible();
  CHECK(zoom.low > full.low && zoom.high < full.high && caret(0));
  key(9, true);
  for (const bool preview : {false, true}) {
    if (preview) key(117);
    const auto name = preview ? "Markdown preview" : "Markdown source";
    CHECK(notebook.preview_active() == preview && focused(notes, name) && caret(0));
    key(37);
    CHECK(focused(notes, name) && caret(first) && chart.viewport().visible() == zoom);
    key(39);
    CHECK(focused(notes, name) && caret(0) && chart.viewport().visible() == zoom);
  }

  // An interior caret would move on either arrow; Down could also change rows.
  key(37);
  CHECK(caret(first));
  key(9, true);
  CHECK(focused(plot, "Chart"));
  key(39);
  const auto shifted = chart.viewport().visible();
  CHECK(shifted.low > zoom.low && shifted.high > zoom.high && caret(first));
  key(37);
  const auto back = chart.viewport().visible();
  CHECK(back.low < shifted.low && back.high < shifted.high && caret(first));
  key(40);
  const auto out = chart.viewport().visible();
  CHECK(out.low < back.low && out.high > back.high && caret(first));
  key(38);
  const auto view = chart.viewport().visible();
  CHECK(focused(plot, "Chart") && view.low > out.low && view.high < out.high && caret(first));

  // Ctrl+arrows split the focused Dock tab, even inside the Markdown preview.
  const auto split = [&](Panel active, Panel sibling, unsigned arrow) {
    const auto source = workspace.session.layout().group_of(active);
    key(arrow, true);
    const auto& layout = workspace.session.layout();
    const auto moved = layout.group_of(active);
    return layout.valid() && moved && moved != source && layout.windows.at(dock_main).focus == moved &&
           layout.tabs(moved)->active == active && layout.group_of(sibling) == source &&
           chart.viewport().visible() == view && caret(first);
  };
  CHECK(split(plot, paper, 37));
  key('8', true);
  CHECK(focused(notes, "Markdown preview") && caret(first));
  CHECK(split(notes, table, 39));
  return 0;
}
