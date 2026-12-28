#include "../../examples/data_grid/scene.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <string_view>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  TestApp app;
  FrameObserver observer(app);
  auto window = app.open_window(WindowOptions{}.size(1160, 720), lab::grid::make_billion());
  window.dispatch_window_focus(true);
  window.draw_frame();
  auto* scene = window.root_view_as<lab::grid::Scene>();
  auto& grid = scene->grid;
  const auto frame = observer.latest(window);
  CHECK(scene->ready && frame && window.input_state().keyboard_focus_element_owner);
  const auto reports = [&](std::string_view text) {
    const auto current = observer.latest(window);
    return current && std::ranges::any_of(current->nodes, [&](const NodeSample& node) {
      return node.focused && node.name == "Data grid" && node.value.contains(text);
    });
  };
  CHECK(reports("Row 1, column 1. Width 144, height 32."));
  CHECK(reports("S sort") && reports("W width") && reports("M move"));
  // A declined key must also remain available to the host. TestApp's
  // dispatch_platform_event reports delivery, not whether the grid consumed it.
  const auto passes_through = [&](KeyboardModifiers modifiers = {}, bool repeated = false) {
    bool consumed = false;
    window.window().with_context([&](const ViewContext& cx) {
      for (unsigned code : {'S', 'W', 'H', 'M'})
        consumed |= grid.handle_event(KeyboardKey{.key_code = code, .modifiers = modifiers,
                                                   .repeated = repeated}, cx).consumed;
      if (!modifiers.control && !modifiers.alt && !modifiers.super && !repeated)
        consumed |= grid.handle_event(KeyboardKey{.key_code = 13, .modifiers = {.control = true}}, cx).consumed;
    });
    return !consumed;
  };
  const auto owner = *window.input_state().keyboard_focus_element_owner;
  window.release_focus(owner);
  CHECK(passes_through());
  window.focus(owner);
  window.dispatch_window_focus(false);
  CHECK(passes_through());
  window.dispatch_window_focus(true);
  CHECK(window.dispatch_platform_event(ImeComposition{.text = "sh"}));
  CHECK(passes_through());
  CHECK(window.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::cancel}));
  CHECK(passes_through({.control = true}) && passes_through({.super = true}));
  CHECK(passes_through({.alt = true}) && passes_through({}, true));

  // The active position follows display order, not a recycled node or a
  // stable row number. Reporting sizes must not trigger a data fetch.
  const auto press = [&](unsigned code, bool reverse = false) {
    window.dispatch_keystroke({.key_code = code, .modifiers = {.shift = reverse}});
    window.draw_frame();
  };
  const auto reads = scene->data.reads;
  CHECK(grid.select({1, 1}) && grid.resize_column(1, 119.5) && grid.resize_row(1, 31.25));
  window.draw_frame();
  CHECK(reports("Row 2, column 2. Width 119.5, height 31.25."));
  CHECK(scene->data.reads == reads);
  press('W');
  press('H');
  CHECK(reports("Width 127.5, height 35.25."));
  press('M', true);
  CHECK(reports("Row 2, column 1. Width 127.5, height 35.25."));
  press('M');
  CHECK(reports("Row 2, column 2."));
  grid.scroll_to(4'000, 4'000);
  window.draw_frame();
  CHECK(!grid.cell_rect(*grid.active()) && reports("Row 2, column 2, offscreen"));
  press('S');
  CHECK(grid.cell_rect(*grid.active()) && !reports("offscreen") && reports("column 2, ascending"));
  press('S');
  CHECK(reports("column 2, descending") && reports("height 35.25"));

  const auto odd = grid.position_of({1, 2});
  CHECK(odd && grid.select(*odd));
  press('F'); // Odd record removed. Never report a stale coordinate or act on a replacement.
  CHECK(!grid.active() && passes_through() && reports("500000 rows, 1000 columns."));
  CHECK(!reports("Row ") && !reports("S sort") && !reports("M move"));
  CHECK(grid.metrics().resident_cells < 250);
  return 0;
}
