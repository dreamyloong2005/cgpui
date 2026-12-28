// Real Dock, Markdown and Signal panels; TestApp events, not device input.
#include "../../examples/studio/panels.hpp"
#include "../../examples/dock/workspace.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <string_view>
#include <variant>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using namespace lab::studio;
  Panels panels({});
  const auto stream = layout_for(Group::stream);
  CHECK(stream.valid() && stream.windows.size() == 1);
  for (const auto& tab : panels.tabs()) CHECK(stream.group_of(tab.id));
  const auto& main_window = stream.windows.at(dock_main);
  const auto* split = std::get_if<DockSplit>(&stream.nodes.at(main_window.root));
  CHECK(split && split->axis == DockAxis::horizontal && split->fraction == 0.52F);
  CHECK(split->first == stream.group_of(notes) && split->second == stream.group_of(plot));
  CHECK(main_window.focus == split->first && stream.tabs(split->first)->active == notes &&
        stream.tabs(split->second)->active == plot);

  lab::dock::Workspace workspace(lab::dock::native_desktop(), &panels);
  TestApp app;
  FrameObserver observer(app);
  auto w = app.open_window(WindowOptions{}.size(1200, 690), lab::dock::make_workspace(workspace));
  const auto key = [&](unsigned code, bool control = true) {
    w.dispatch_keystroke({.key_code = code, .modifiers = {.control = control}});
    w.draw_frame();
  };
  const auto node = [&](std::string_view name) {
    const auto frame = observer.latest(w);
    const auto item = std::ranges::find(frame->nodes, name, &NodeSample::name);
    return item == frame->nodes.end() ? NodeSample{} : *item;
  };
  const auto focused = [&](Panel panel, std::string_view name) {
    const auto& layout = workspace.session.layout();
    const auto item = node(name);
    return layout.windows.at(dock_main).focus == layout.group_of(panel) &&
           item.focusable && item.element_id && item.element_id == w.input_state().keyboard_focus_element_owner;
  };
  const auto mounted = [&] {
    return panels.ready(notes) && panels.ready(plot) && panels.owner(notes) == w.runtime_id() &&
           panels.owner(plot) == w.runtime_id() && !panels.owner(table).value && !panels.owner(paper).value;
  };
  w.draw_frame();
  CHECK(panels.ready(table) && panels.ready(plot) && !panels.ready(notes));
  key('8');
  CHECK(mounted() && focused(notes, "Markdown source") && node("Markdown preview").focusable);
  const auto left = node("Markdown preview").bounds, right = node("Chart").bounds;
  CHECK(left && right && left->origin.x + left->size.width <= right->origin.x);
  auto& notebook = panels.notebook.workspace;
  const auto& editor = notebook.editor();
  const auto& doc = editor.document();
  const auto& signal = panels.signal.signal;
  const auto& chart = panels.signal.chart;
  const std::string original(doc.source());
  CHECK(doc.blocks().size() == 10'000 && !editor.can_undo() && !editor.can_redo());
  CHECK(signal.size() == 1'000'000 && chart.metrics().visible == signal.size());
  const auto start = chart.metrics();
  const auto unchanged = [&](const charts::Metrics& before) {
    const auto now = chart.metrics();
    return now.queries == before.queries && now.builds == before.builds &&
           now.uploads == before.uploads && now.bytes == before.bytes;
  };

  // Keydown and text are separate events. A space in the notebook must
  // not be mistaken for the Signal panel's append shortcut.
  key(39, false);
  key(39, false);
  key(32, false);
  CHECK(editor.head() == 2 && doc.source() == original);
  CHECK(w.dispatch_platform_event(TextInput{"潮 "}));
  const std::string edited(doc.source());
  CHECK(edited.starts_with("# 潮 North") && editor.can_undo() && editor.head() == 6);
  CHECK(node("Markdown source").value.contains("# 潮 North") &&
        node("Markdown preview").value.contains(": 潮 North"));
  CHECK(signal.size() == 1'000'000 && unchanged(start));

  key(9);
  CHECK(focused(plot, "Chart"));
  key(32, false);
  CHECK(signal.size() == 1'004'096 && chart.metrics().visible == signal.size());
  CHECK(node("Chart").value.starts_with("1004096 samples"));
  CHECK(chart.metrics().queries == start.queries + 1 && chart.metrics().builds == start.builds + 1 &&
        chart.metrics().uploads == start.uploads + 1 && chart.metrics().bytes > start.bytes);
  (void)w.dispatch_platform_event(TextInput{"discard"});
  key('B');
  key('Z');
  key(117, false);
  CHECK(focused(plot, "Chart") && !notebook.preview_active() && doc.source() == edited);
  CHECK(editor.can_undo() && !editor.can_redo() && editor.head() == 6);

  // A historical viewport has a right clipping neighbour already.
  // Appending updates the domain without rebuilding the visible bitmap.
  key(38, false);
  const auto history = chart.viewport().visible();
  const auto cached = chart.metrics();
  CHECK(history.high < chart.viewport().domain().high && cached.visible < signal.size());
  key(32, false);
  CHECK(signal.size() == 1'008'192 && chart.viewport().domain().high == 1'008'191);
  CHECK(chart.viewport().visible() == history && unchanged(cached) && doc.source() == edited);
  key(9);
  CHECK(focused(notes, "Markdown source"));
  key(117, false);
  CHECK(focused(notes, "Markdown preview") && notebook.preview_active());
  CHECK(w.dispatch_platform_event(ImeComposition{.text = "hai"}) && notebook.composing());
  key(9);
  CHECK(focused(plot, "Chart") && !notebook.composing());
  key(9);
  CHECK(focused(notes, "Markdown preview"));
  CHECK(w.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "late"}));
  CHECK(doc.source() == edited && unchanged(cached));

  // Unmount each pane in turn. Neither model nor undo history belongs
  // to the lifetime of its current Dock group.
  key('3');
  CHECK(!panels.owner(notes).value && panels.ready(plot) && editor.can_undo());
  key('4');
  CHECK(panels.ready(notes) && !panels.owner(plot).value && doc.source() == edited);
  key('8');
  CHECK(mounted() && focused(notes, "Markdown preview"));
  CHECK(signal.size() == 1'008'192 && chart.viewport().visible() == history);
  key('Z');
  CHECK(doc.source() == original && editor.head() == 2 && !editor.can_undo() && editor.can_redo());
  w.simulate_resize({640, 480}, {1});
  w.draw_frame();
  CHECK(!panels.ready(notes) && !node("Markdown source").element_id && editor.can_redo());
  w.simulate_resize({2400, 1380}, {2});
  w.draw_frame();
  CHECK(mounted() && focused(notes, "Markdown preview") && chart.viewport().visible() == history);
  key('Y');
  CHECK(doc.source() == edited && signal.size() == 1'008'192);
  key('Z');
  CHECK(doc.source() == original && !editor.can_undo());

  // Ctrl+F belongs to Dock. F3 opens Find without detaching Notes;
  // replace-all must not maximize the group or dirty the adjacent chart.
  const auto stable = chart.metrics();
  key(114, false);
  CHECK(notebook.search_open() && focused(notes, "Markdown find") && mounted());
  CHECK(w.dispatch_platform_event(TextInput{"North Sound"}));
  key(13, false);
  CHECK(editor.anchor() == 2 && editor.head() == 13 && !editor.can_undo());
  key('H');
  CHECK(focused(notes, "Markdown replacement"));
  CHECK(w.dispatch_platform_event(TextInput{"北湾"}));
  w.dispatch_keystroke({.key_code = 13, .modifiers = {.shift = true, .control = true}});
  w.draw_frame();
  CHECK(mounted() && !workspace.session.layout().windows.at(dock_main).maximized);
  CHECK(doc.line(0).starts_with("# 北湾") && doc.line(17).contains("北湾") && editor.can_undo());
  CHECK(unchanged(stable) && focused(notes, "Markdown replacement"));
  CHECK(w.dispatch_platform_event(ImeComposition{.text = "hai"}) && notebook.composing());
  key(9);
  CHECK(focused(plot, "Chart") && !notebook.composing());
  CHECK(w.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "late"}));
  CHECK(node("Markdown replacement").value == "北湾");
  key(9);
  CHECK(focused(notes, "Markdown preview"));
  key(27, false);
  CHECK(!notebook.search_open() && focused(notes, "Markdown preview"));
  key('Z');
  CHECK(doc.source() == original && !editor.can_undo() && unchanged(stable));

  // The same Dock host can outlive the renderer's idle image cache.
  // The same slot and extent must not be mistaken for residency.
  CHECK(panels.signal.chart.viewport().reset());
  w.simulate_resize({1200, 690}, {1});
  w.draw_frame();
  const auto overview = chart.metrics();
  panels.signal.chart.set_compact_uploads(true);
  w.draw_frame();
  const auto visible = chart.metrics();
  CHECK(visible.builds == overview.builds && visible.uploads == overview.uploads + 1);
  const auto payload = visible.bytes - overview.bytes;
  CHECK(payload && payload <= visible.width * visible.height * 3);
  for (const bool interrupted : {false, true}) {
    const auto before = chart.metrics();
    key('4');
    CHECK(!panels.owner(plot).value);
    for (int i = 0; i < 61; ++i) w.draw_frame();
    if (interrupted) {
      // A layout without paint must not split the idle interval in two.
      const auto presents = w.render_snapshot().present_count;
      // A window callback defers the redraw normally requested by restore.
      w.window().with_context([&](ViewContext cx) {
        if (workspace.session.restore(stream)) (void)w.root_view()->render(cx);
      });
      CHECK(mounted() && unchanged(before));
      CHECK(w.render_snapshot().present_count == presents);
      key('4');
    }
    for (int i = 0; i < 61; ++i) w.draw_frame();
    CHECK(!panels.owner(plot).value && unchanged(before));
    key('8');
    CHECK(mounted() && chart.viewport().visible() == chart.viewport().domain() && doc.source() == original);
    const auto resumed = chart.metrics();
    CHECK(resumed.uploads == before.uploads + 1 && resumed.bytes == before.bytes + payload);
    CHECK(resumed.builds == before.builds && resumed.queries == before.queries);
    w.draw_frame();
    CHECK(unchanged(resumed));
  }
  return 0;
}
