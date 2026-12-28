#include "../../examples/studio/panels.hpp"
#include "../../examples/dock/workspace.hpp"
#include "cgpui/ui/test_app.hpp"

#include <chrono>
#include <iostream>
#include <thread>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using namespace lab::studio;
  using namespace std::chrono_literals;
  Panels panels({});
  lab::dock::Workspace workspace(lab::dock::native_desktop(), &panels);
  TestApp app;
  auto w = app.open_window(WindowOptions{}.size(1200, 690), lab::dock::make_workspace(workspace));
  w.draw_frame();
  auto& map = panels.atlas.map;
  const auto chart = panels.signal.chart.metrics();
  const auto cells = panels.data.grid.metrics().requested_cells;
  const auto select = [&](unsigned code) {
    w.dispatch_keystroke({.key_code = code, .modifiers = {.control = true}});
    w.draw_frame();
  };
  auto& editor = panels.notebook.workspace.editor();
  for (int i = 0; i != 100; ++i) {
    select('4');
    CHECK(panels.ready(notes) && editor.replace("abc"));
    select('5');
    CHECK(panels.ready(islands) && panels.ready(orbit));
    CHECK(map.camera().set({-160.0 + 3 * i, 0}, 6));
    w.draw_frame();
    select('7');
    CHECK(!map.stats().visible && !map.stats().jobs.queued && !panels.movie.ticking());
    CHECK(editor.undo() && !editor.can_undo());
    select('3');
    CHECK(workspace.session.layout().valid() && workspace.windows.size() == 1);
    CHECK(panels.ready(plot) && panels.ready(table));
    app.drain_task_completions();
    CHECK(map.stats().jobs.peak_active <= 2 && map.stats().peak_resident <= 32 * 1024 * 1024);
  }
  const auto deadline = std::chrono::steady_clock::now() + 5s;
  while (map.stats().jobs.active) {
    CHECK(std::chrono::steady_clock::now() < deadline);
    app.drain_task_completions();
    std::this_thread::sleep_for(1ms);
  }
  app.run_until_parked();
  CHECK(map.stats().jobs.cancelled && map.stats().jobs.stale == map.stats().jobs.cancelled);
  CHECK(panels.data.grid.metrics().requested_cells == cells);
  CHECK(panels.signal.chart.metrics().builds == chart.builds);
  CHECK(panels.signal.chart.metrics().uploads == chart.uploads);
  std::size_t records = 1;
  w.window().with_context([&](const ViewContext& cx) { records = cx.diagnostics_snapshot().task_count; });
  CHECK(records == 0);
}
