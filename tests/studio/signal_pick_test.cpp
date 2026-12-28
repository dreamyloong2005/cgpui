// The same shifted arrow means text selection or raw chart inspection, never both.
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
  const auto key = [&](unsigned code, KeyboardModifiers mods = {}) {
    w.dispatch_keystroke({.key_code = code, .modifiers = mods});
    w.draw_frame();
  };
  w.draw_frame();
  key('8', {.control = true});
  CHECK(panels.ready(notes) && panels.ready(plot));
  const auto& editor = panels.notebook.workspace.editor();
  const std::string original(editor.document().source());
  const auto& chart = panels.signal.chart;
  const auto start = chart.metrics();
  key(39, {.shift = true});
  CHECK(!chart.hover() && editor.head() == 1 && editor.anchor() == 0);

  key(9, {.control = true});
  key(39, {.shift = true});
  CHECK(chart.hover() && chart.hover()->index == 0);
  key(39, {.shift = true});
  CHECK(chart.hover() && chart.hover()->index == 1 && chart.metrics().uploads == start.uploads);
  CHECK(editor.head() == 1 && editor.anchor() == 0 && editor.document().source() == original);
  key(32);
  CHECK(chart.metrics().visible == 1'004'096 && chart.hover() && chart.hover()->index == 1);
  key(38);
  CHECK(!chart.hover()); // The inspected sample left the visible range.
  const auto zoom = chart.viewport().visible();
  key(37, {.shift = true});
  CHECK(chart.hover() && chart.hover()->point.x <= zoom.high);
  key(9, {.control = true});
  CHECK(!chart.hover());
  key(39, {.shift = true});
  CHECK(!chart.hover() && chart.viewport().visible() == zoom);
  CHECK(editor.head() == 2 && editor.anchor() == 0 && editor.document().source() == original);
  return 0;
}
