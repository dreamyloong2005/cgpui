#include "../../examples/data_grid/scene.hpp"
#include "cgpui/ui/observation/observer.hpp"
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
  const auto count = grid.metrics().resident_cells;
  CHECK(count < 250 && frame->nodes.size() <= count + grid.metrics().visible_columns + 2);
  CHECK(std::ranges::count(frame->nodes, AccessibilityRole::list_item, &NodeSample::role) == count);
  const auto header_has = [&](std::string_view name, std::string_view value) {
    const auto current = observer.latest(window);
    return current && std::ranges::any_of(current->nodes, [&](const NodeSample& node) {
      return node.role == AccessibilityRole::label && node.name == name &&
             node.value == value && !node.focusable;
    });
  };
  CHECK(header_has("Record ID", ""));
  const auto press = [&](Point p) { window.dispatch_pointer_button(MouseButton::left, true, p); };
  const auto release = [&](Point p) {
    window.dispatch_pointer_button(MouseButton::left, false, p);
    window.draw_frame();
  };
  press({238, 138});
  window.dispatch_pointer_move({482, 222});
  release({482, 222});
  CHECK(grid.selected({1, 1}) && grid.selected({4, 3}) && !grid.selected({0, 1}));
  CHECK(scene->data.reads == count && !window.input_state().pointer_captured);
  press({338, 72});
  window.dispatch_pointer_move({368, 72});
  release({368, 72});
  CHECK(grid.cell_rect({0, 1})->size.width == 150);
  press({28, 152});
  window.dispatch_pointer_move({28, 168});
  release({28, 168});
  CHECK(grid.cell_rect({1, 1})->size.height == 48);
  const auto id = grid.selection()->active.column;
  press({515, 72});
  release({252, 72});
  CHECK(grid.selection()->active.column == id && grid.active()->column == 1);
  press({255, 72});
  window.dispatch_pointer_move({550, 72});
  window.dispatch_keystroke({.key_code = 27});
  release({550, 72});
  CHECK(grid.active()->column == 1 && !window.input_state().pointer_captured);
  press({255, 72});
  CHECK(window.input_state().pointer_captured);
  const auto dragging = grid.query();
  window.dispatch_keystroke({.key_code = 13, .modifiers = {.control = true}});
  window.dispatch_keystroke({.key_code = 'M'});
  window.dispatch_keystroke({.key_code = 'S'});
  CHECK(grid.active()->column == 1);
  CHECK(grid.query() == dragging && window.input_state().pointer_captured);
  grid.set_query({.version = 5});
  release({550, 72});
  CHECK(!window.input_state().pointer_captured && grid.active()->column == 1);
  press({255, 72});
  release({255, 72});
  CHECK(grid.query().sort_by == id && grid.selection()->active.row == 5);
  const auto ctrl = [&](unsigned key) {
    window.dispatch_keystroke({.key_code = key, .modifiers = {.control = true}});
    window.draw_frame();
  };
  const auto title = "Metric " + std::to_string(id - 1);
  const auto selection = *grid.selection();
  const auto ascending = grid.query();
  CHECK(!ascending.descending && header_has(title, "ascending"));
  window.dispatch_keystroke({.key_code = 13});
  window.dispatch_keystroke({.key_code = 13, .modifiers = {.shift = true, .control = true}});
  window.dispatch_keystroke({.key_code = 13, .modifiers = {.control = true, .alt = true}});
  window.dispatch_keystroke({.key_code = 13, .modifiers = {.control = true, .super = true}});
  window.dispatch_keystroke({.key_code = 13, .modifiers = {.control = true}, .repeated = true});
  window.dispatch_keystroke({.key_code = 13, .action = KeyAction::released, .modifiers = {.control = true}});
  CHECK(grid.query() == ascending);
  const auto before = scene->data.reads;
  ctrl(13);
  CHECK(grid.query().version == ascending.version + 1 && grid.query().sort_by == id);
  CHECK(grid.query().descending && header_has(title, "descending"));
  CHECK(grid.selection() && grid.selection()->anchor == selection.anchor &&
        grid.selection()->active == selection.active && grid.active()->column == 1);
  CHECK(grid.cell_rect(*grid.active()) && grid.key_at(*grid.active()) == selection.active);
  CHECK(scene->data.reads - before == grid.metrics().resident_cells && grid.metrics().resident_cells < 250);
  ctrl(36);
  window.dispatch_keystroke({.key_code = 13, .modifiers = {.super = true}});
  window.draw_frame();
  CHECK(grid.query().sort_by == 1 && !grid.query().descending);
  CHECK(header_has("Record ID", "ascending") && header_has(title, ""));
  ctrl(35);
  CHECK(grid.active()->row == 999'999 && grid.active()->column == 999);
  CHECK(grid.cell_rect(*grid.active()) && grid.cell_rect({0, 0}));
  const auto step = [&](unsigned code, bool reverse = false) {
    window.dispatch_keystroke({.key_code = code, .modifiers = {.shift = reverse}});
    window.draw_frame();
  };
  step('M');
  CHECK(grid.active()->column == 999);
  step('W');
  step('H');
  const auto last = grid.cell_rect(*grid.active());
  CHECK(last && last->size.width == 128 && last->size.height == 36);
  ctrl(36);
  CHECK(grid.metrics().scroll_x == 0 && grid.metrics().scroll_y == 0);
  window.dispatch_keystroke({.key_code = 39, .modifiers = {.shift = true}});
  window.dispatch_keystroke({.key_code = 40, .modifiers = {.shift = true}});
  window.dispatch_keystroke({.key_code = 16, .action = KeyAction::released});
  CHECK(grid.selected({0, 0}) && grid.selected({1, 1}) && !grid.selected({2, 0}));
  const auto keys = *grid.selection();
  const auto reads = scene->data.reads;
  step('W');
  CHECK(scene->data.reads == reads); // Same visible columns.
  step('H');
  CHECK(grid.cell_rect({1, 1})->size.width == 128 && grid.cell_rect({1, 1})->size.height == 52);
  step('W', true);
  step('H', true);
  CHECK(grid.cell_rect({1, 1})->size.width == 120 && grid.cell_rect({1, 1})->size.height == 48);
  CHECK(scene->data.reads - reads <= 3 * 250); // Only new visible snapshots.
  step('M', true);
  step('M', true); // Reached the first (frozen) slot. No wrap.
  CHECK(grid.active()->column == 0 && grid.key_at({1, 0}) == keys.active);
  CHECK(grid.selection()->anchor == keys.anchor && grid.selected({0, 1}));
  step('M');
  CHECK(grid.active()->column == 1 && grid.key_at({1, 1}) == keys.active);
  CHECK(grid.selection()->anchor == keys.anchor && grid.selected({0, 0}));
  window.dispatch_pointer_scroll({0, -2}, {200, 215});
  window.draw_frame();
  CHECK(grid.metrics().scroll_y > 0 && grid.cell_rect({0, 0}));
  window.dispatch_keystroke({.key_code = 'F'});
  window.simulate_resize({2320, 1440}, DpiScale{2});
  window.draw_frame();
  CHECK(grid.row_count() == 500000 && grid.metrics().resident_cells < 250);
  step('S');
  CHECK(grid.query().sort_by == keys.active.column && !grid.query().descending);
  CHECK(grid.query().filter == "even" && grid.selection()->active == keys.active);
  CHECK(grid.cell_rect(*grid.active())->size.height == 48);
  CHECK(grid.resize_column(1, 51) && grid.resize_row(grid.active()->row, 21));
  step('W', true);
  step('H', true);
  CHECK(grid.cell_rect(*grid.active())->size.width == 48 && grid.cell_rect(*grid.active())->size.height == 20);
  CHECK(window.render_snapshot().present_count > 0);
  return 0;
}
