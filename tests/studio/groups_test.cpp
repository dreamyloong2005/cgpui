#include "../../examples/studio/panels.hpp"
#include "../../examples/dock/workspace.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <thread>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using namespace lab::studio;
  using namespace std::chrono_literals;
  Panels panels({});
  for (const auto group : {Group::data, Group::documents, Group::field, Group::contention,
                           Group::journal, Group::stream}) {
    const auto layout = layout_for(group);
    CHECK(layout.valid() && layout.windows.size() == 1 && panels.tabs().size() == 8);
    for (const auto& tab : panels.tabs()) CHECK(!tab.closable && layout.group_of(tab.id));
  }
  lab::dock::Workspace workspace(lab::dock::native_desktop(), &panels);
  TestApp app;
  FrameObserver observer(app);
  auto w = app.open_window(WindowOptions{}.size(1200, 690), lab::dock::make_workspace(workspace));
  const auto key = [&](unsigned code, bool ctrl = true, bool shift = false) {
    w.dispatch_keystroke({.key_code = code, .modifiers = {.shift = shift, .control = ctrl}});
    w.draw_frame();
  };
  const auto node = [&](std::string_view name) {
    const auto frame = observer.latest(w);
    return frame && std::ranges::any_of(frame->nodes, [&](const auto& item) {
      return item.name == name && item.focusable && item.role != AccessibilityRole::tab;
    });
  };
  const auto& session = workspace.session;
  auto& grid = panels.data.grid;
  const auto& signal = panels.signal;
  auto& map = panels.atlas.map;
  auto& model = panels.object.model;
  w.draw_frame();
  CHECK(panels.ready(table) && panels.ready(plot) && !panels.ready(notes) && !map.stats().jobs.started);
  CHECK(node("Data grid") && !node("Markdown source") && grid.row_count() == 1'000'000);
  CHECK(grid.metrics().resident_cells < 500 && signal.signal.size() == 1'000'000);
  key(40, false);
  CHECK(grid.active() && grid.active()->row == 1);
  key(9);
  key(32, false);
  CHECK(signal.signal.size() == 1'004'096);
  const auto builds = signal.chart.metrics().builds;
  const auto uploads = signal.chart.metrics().uploads;
  const auto reads = grid.metrics().requested_cells;

  key('4');
  CHECK(panels.ready(notes) && !panels.ready(paper) && !panels.owner(table).value);
  CHECK(node("Markdown source") && !node("Data grid") && !panels.book.reader.status().images.jobs.started);
  auto& editor = panels.notebook.workspace.editor();
  CHECK(w.dispatch_platform_event(TextInput{"Test "}) && editor.can_undo());
  CHECK(editor.document().source().starts_with("Test ") && !map.stats().jobs.started);
  key('5');
  CHECK(panels.ready(islands) && panels.ready(orbit) && !panels.ready(video) && !panels.movie.ticking());
  CHECK(node("Map") && node("3D scene") && !node("Markdown source"));
  CHECK(map.stats().jobs.active && map.stats().jobs.queued);
  // Switch before draining the completion queue. The next layout must
  // cancel even workers that already produced a bitmap.
  key('3');
  CHECK(!panels.owner(islands).value && !map.stats().visible && !map.stats().jobs.queued);
  CHECK(map.stats().jobs.cancelled && !map.stats().uploads);
  const auto started = map.stats().jobs.started;
  const auto wait = [&](bool visible) {
    const auto until = std::chrono::steady_clock::now() + 5s;
    do {
      app.drain_task_completions();
      w.draw_frame();
      const auto jobs = map.stats().jobs;
      if (!jobs.queued && !jobs.active && map.visible_ready() == visible) return true;
      std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < until);
    return false;
  };
  CHECK(wait(false) && map.stats().jobs.stale && map.stats().jobs.started == started);
  CHECK(grid.active() && grid.active()->row == 1 && grid.metrics().requested_cells == reads);
  CHECK(signal.chart.metrics().builds == builds && signal.chart.metrics().uploads == uploads);
  CHECK(!map.stats().uploads);
  key('5');
  CHECK(wait(true) && map.stats().jobs.started > started && map.stats().uploads);
  const auto cached = map.stats().jobs.started;
  w.dispatch_window_focus(true);
  key(9); // Ctrl+Tab from the video group to 3D.
  CHECK(session.layout().windows.at(dock_main).focus == session.layout().group_of(orbit));
  // Both visible panels accept N, Shift+N, Esc and the page keys. Dock
  // traversal must change only the recipient, not the selected objects.
  const auto pass = model.pass();
  CHECK(pass && !map.selected() && !model.selected());
  key('N', false);
  CHECK(model.selected() == 1 && !map.selected() && model.pass() == pass);
  key('N', false);
  CHECK(model.selected() == 2 && !map.selected() && model.pass() == pass);
  key('N', false);
  CHECK(model.selected() == 1 && !map.selected() && model.pass() == pass);
  key('N', false, true);
  CHECK(model.selected() == 2 && !map.selected() && model.pass() == pass);

  key(9); // Ctrl+Tab wraps from the last pane to Map.
  key('N', false);
  CHECK(map.selected() == 1 && model.selected() == 2);
  key('N', false);
  CHECK(map.selected() == 2 && model.selected() == 2);
  key('N', false, true);
  CHECK(map.selected() == 1 && model.selected() == 2 && model.pass() == pass);
  key(27, false);
  CHECK(!map.selected() && model.selected() == 2);
  key('N', false);
  key(9, true, true); // Ctrl+Shift+Tab returns to the 3D pane.
  CHECK(map.selected() == 1 && model.selected() == 2 && model.pass() == pass);
  const auto zoom = map.camera().zoom();
  const auto distance = model.camera().distance;
  key(33, false);
  const auto closer = model.camera().distance;
  CHECK(closer < distance && map.camera().zoom() == zoom && model.pass() != pass);
  key(34, false);
  CHECK(model.camera().distance > closer && map.camera().zoom() == zoom);
  CHECK(model.selected() == 2 && map.selected() == 1);
  const auto moved = model.pass();
  key(27, false);
  CHECK(!model.selected() && map.selected() == 1 && model.pass() == moved);

  const auto yaw = model.camera().yaw;
  key(39, false);
  CHECK(model.camera().yaw != yaw);
  const auto chosen = model.camera().yaw;
  key(13);
  CHECK(session.layout().windows.at(dock_main).maximized && !node("Map") && !map.stats().visible);
  key('N', false);
  CHECK(model.selected() == 1 && map.selected() == 1);
  key(13);
  CHECK(wait(true) && map.stats().jobs.started == cached && model.camera().yaw == chosen);
  key('N', false);
  CHECK(model.selected() == 2 && map.selected() == 1);
  key('6');
  CHECK(panels.ready(islands) && !panels.owner(orbit).value && !panels.ready(paper));
  key('4');
  key('Z');
  CHECK(!editor.can_undo() && editor.can_redo() && !editor.document().source().starts_with("Test "));
  // Xvfb defaults to 640x480 on some distributions. Dock can fit on
  // that desktop, but its 52% pane cannot host the two Markdown columns.
  w.simulate_resize({640, 480}, {1});
  w.draw_frame();
  CHECK(!panels.ready(notes) && !node("Markdown source") && !node("Markdown preview"));
  CHECK(editor.can_redo());
  w.simulate_resize({1480, 920}, {2});
  w.draw_frame();
  CHECK(!panels.ready(notes) && !node("Markdown source"));
  w.simulate_resize({2400, 1380}, {2});
  w.draw_frame();
  CHECK(panels.ready(notes) && node("Markdown source"));
  key('Y');
  CHECK(editor.document().source().starts_with("Test "));
  return 0;
}
