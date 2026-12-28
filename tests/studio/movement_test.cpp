// Real studio panels, simulated windows and input. No device or network required.
#include "../../examples/studio/panels.hpp"
#include "../../examples/dock/workspace.hpp"
#include "cgpui/ui/test_app.hpp"

#include <chrono>
#include <iostream>
#include <string>
#include <thread>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using namespace std::chrono_literals;

void key(const TestAppWindow& w, unsigned code, bool control = true) {
  w.dispatch_keystroke({.key_code = code, .modifiers = {.control = control}});
  if (w.active()) w.draw_frame();
}

bool settle(TestApp& app, const maps::Map& map) {
  // Only drain callbacks: a stale owner must not be masked by forced frames.
  const auto deadline = std::chrono::steady_clock::now() + 15s;
  do {
    app.run_until_parked();
    const auto jobs = map.stats().jobs;
    if (!jobs.active && !jobs.queued && map.visible_ready()) return true;
    if (!map.visible_error().empty()) return false;
    std::this_thread::sleep_for(1ms);
  } while (std::chrono::steady_clock::now() < deadline);
  return false;
}
} // namespace

int main() {
  using namespace lab::studio;
  Panels panels({});
  lab::dock::Workspace workspace(lab::dock::native_desktop(), &panels);
  TestApp app;
  auto w = app.open_window(WindowOptions{}.size(panels.floating_size()), lab::dock::make_workspace(workspace));
  const auto child = [&] { return app.window(workspace.windows.rbegin()->second).value(); };
  const auto mounted = [&](Panel panel, const TestAppWindow& target) {
    return panels.ready(panel) && panels.owner(panel) == target.runtime_id();
  };
  w.draw_frame();

  // Maximize the focused chart so its raster dimensions match the floating
  // window. A rebuild would otherwise conceal a missed renderer transfer.
  auto& chart = panels.signal.chart;
  key(w, 9); // Ctrl+Tab
  key(w, 38, false);
  const auto zoomed = chart.viewport().visible();
  CHECK(zoomed != chart.viewport().domain());
  key(w, 13); // Ctrl+Enter
  CHECK(mounted(plot, w) && !panels.owner(table).value);
  const auto before = chart.metrics();
  CHECK(before.vertices && before.uploads);
  key(w, 'F');
  CHECK(workspace.windows.size() == 2);
  auto graph = child();
  graph.draw_frame();
  CHECK(mounted(plot, graph) && chart.viewport().visible() == zoomed);
  CHECK(chart.metrics().uploads == before.uploads + 1 && chart.metrics().builds == before.builds);
  key(graph, 'M');
  w.draw_frame();
  CHECK(!graph.active() && mounted(plot, w) && workspace.windows.size() == 1);
  CHECK(chart.metrics().uploads == before.uploads + 2 && chart.metrics().builds == before.builds);
  CHECK(chart.metrics().queries == before.queries && chart.viewport().visible() == zoomed);

  // The source and preview share history, not a live composition between windows.
  w.simulate_resize({1200, 690}, {1});
  key(w, '4');
  CHECK(mounted(notes, w));
  auto& notebook = panels.notebook.workspace;
  auto& editor = notebook.editor();
  const auto& doc = editor.document();
  const std::string initial(doc.source());
  key(w, 39, false);
  key(w, 39, false);
  CHECK(editor.head() == 2 && w.dispatch_platform_event(TextInput{"Log "}));
  const std::string edited(doc.source());
  CHECK(edited.starts_with("# Log North") && editor.can_undo());
  key(w, 117, false); // F6: use preview
  CHECK(notebook.preview_active() && w.dispatch_platform_event(ImeComposition{.text = "old"}));
  CHECK(notebook.composing() && doc.source() == edited);
  key(w, 'F');
  CHECK(workspace.windows.size() == 2 && !notebook.composing());
  auto draft = child();
  draft.draw_frame();
  CHECK(mounted(notes, draft) && notebook.preview_active() && editor.head() == 6);
  CHECK(draft.dispatch_platform_event(ImeComposition{.text = "hai"}));
  CHECK(w.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "late"}));
  CHECK(notebook.composing() && doc.source() == edited);
  CHECK(draft.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "海"}));
  CHECK(!notebook.composing() && doc.source().starts_with("# Log 海North"));
  key(draft, 'M');
  w.draw_frame();
  CHECK(!draft.active() && mounted(notes, w) && notebook.preview_active());
  key(w, 'Z');
  CHECK(doc.source() == edited && editor.head() == 6);
  key(w, 'Z');
  CHECK(doc.source() == initial && !editor.can_undo());
  key(w, 'Y');
  key(w, 'Y');
  CHECK(doc.source().starts_with("# Log 海North") && !editor.can_redo());

  // Same-size atlas transfer must reuse the decoded synthetic XYZ tiles
  // but upload them anew for the second renderer.
  w.simulate_resize(panels.floating_size(), {1});
  key(w, '6');
  key(w, 13);
  auto& map = panels.atlas.map;
  CHECK(mounted(islands, w) && settle(app, map));
  const auto beacon = map.camera().project({179.5, 10});
  w.dispatch_pointer_button(MouseButton::left, true, beacon);
  w.dispatch_pointer_button(MouseButton::left, false, beacon);
  w.draw_frame();
  CHECK(map.selected() == 4 && !w.input_state().pointer_captured);
  const auto tiles = map.stats();
  const auto center = map.camera().center();
  key(w, 'F');
  CHECK(workspace.windows.size() == 2);
  auto atlas = child();
  atlas.draw_frame();
  CHECK(mounted(islands, atlas) && settle(app, map));
  CHECK(map.stats().jobs.started == tiles.jobs.started && map.stats().uploads == tiles.uploads + tiles.visible);
  CHECK(map.selected() == 4 && map.camera().center() == center);
  key(w, 39, false);
  CHECK(map.camera().center() == center);

  // Close the owner before draining any higher-zoom tile completions.
  key(atlas, 33, false);
  CHECK(map.camera().zoom() == 4 && map.stats().jobs.active);
  key(atlas, 'M');
  w.draw_frame();
  CHECK(!atlas.active() && workspace.windows.size() == 1 && mounted(islands, w));
  CHECK(map.stats().jobs.cancelled > tiles.jobs.cancelled && settle(app, map));
  CHECK(map.stats().jobs.stale > tiles.jobs.stale && map.last_tile_draws().exact == map.stats().visible);
  CHECK(map.selected() == 4 && map.camera().zoom() == 4 && map.camera().center() == center);
  key(w, 39, false);
  CHECK(map.camera().center() != center);
  key(w, '3');
  CHECK(!panels.owner(islands).value && !map.stats().visible && mounted(plot, w));
  return 0;
}
