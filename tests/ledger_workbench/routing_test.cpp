#include "fixture.hpp"

#include "cgpui/ui/observation/observer.hpp"

#include <algorithm>

int main() {
  Files files;
  Fixture f(files);
  FrameObserver observer(f.app);
  auto w = f.open();
  auto& dates = f.panels.picker;
  auto& scene = f.panels.ledger;
  auto& grid = scene.grid;
  CHECK(f.settle(w));

  // Ctrl+Enter is Dock's command even inside a date field. Preserve
  // that exact field and draft rather than committing a partial date.
  for (bool composing : {true, false}) {
    const auto type = [&](const char* value) {
      if (!composing) return w.dispatch_platform_event(TextInput{value});
      return w.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = value});
    };
    click(w, dates.field_rect(1).value());
    CHECK(w.dispatch_platform_event(TextInput{"20"}) && dates.draft(1) == "20");
    if (composing) CHECK(w.dispatch_platform_event(ImeComposition{.text = "er"}));
    key(w, 13, true);
    w.draw_frame();
    CHECK(f.workspace.session.layout().windows.at(dock_main).maximized);
    CHECK(type("2") && dates.draft(1) == "202");
    if (composing) CHECK(w.dispatch_platform_event(ImeComposition{.text = "si"}));
    key(w, 13, true);
    CHECK(f.settle(w) && !f.workspace.session.layout().windows.at(dock_main).maximized);
    CHECK(type("4") && dates.draft(1) == "2024" && dates.draft().empty());
    key(w, 27);
    CHECK(dates.draft(1).empty() && !dates.value() && grid.row_count() == 4096);
  }
  w.simulate_resize({900, 700}, DpiScale{1});
  CHECK(f.settle(w) && !dates.field_rect());
  key(w, 13, true);
  w.draw_frame();
  CHECK(dates.field_rect() && f.workspace.session.layout().windows.at(dock_main).maximized);
  const auto cursor = dates.cursor();
  key(w, 39);
  CHECK(dates.cursor() == shift_days(cursor, 1));
  key(w, 13, true);
  w.simulate_resize({1200, 700}, DpiScale{1});
  CHECK(f.settle(w) && dates.field_rect());

  // Keyboard resizing through the calendar minimum must leave the
  // divider in charge, including the first key after the fields return.
  const auto frame = observer.latest(w);
  CHECK(frame);
  const auto separator = std::ranges::find(frame->nodes, AccessibilityRole::separator, &NodeSample::role);
  CHECK(separator != frame->nodes.end() && separator->element_id);
  const auto divider = *separator->element_id;
  w.focus(divider);
  key(w, 36);
  CHECK(f.settle(w) && !dates.field_rect() && w.input_state().keyboard_focus_element_owner == divider);
  for (int i = 0; i < 4; ++i) {
    key(w, 39, false, true);
    CHECK(f.settle(w) && w.input_state().keyboard_focus_element_owner == divider);
  }
  CHECK(dates.field_rect() && dates.cursor() == shift_days(cursor, 1));
  click(w, grid.cell_rect({1, 1}).value());
  key(w, 113);
  CHECK(scene.editing());
  // The calendar's four focus nodes disappear and return. The live cell
  // must not silently lose its editor or dispatch to a recycled ID.
  w.simulate_resize({900, 700}, DpiScale{1});
  CHECK(f.settle(w) && !dates.field_rect() && scene.editing());
  CHECK(w.dispatch_platform_event(TextInput{"Resized"}));
  CHECK(scene.editing());
  w.simulate_resize({1200, 700}, DpiScale{1});
  CHECK(f.settle(w) && dates.field_rect() && scene.editing());
  key(w, 13);
  CHECK(f.settle(w) && grid.cell_text({1, 1}) == "Resized");

  const auto preedit = ImeComposition{.text = "zhong"};
  const auto late = ImeComposition{.phase = ImeCompositionPhase::commit, .text = "迟到"};
  key(w, 113);
  CHECK(scene.editing() && w.dispatch_platform_event(preedit));
  click(w, dates.field_rect().value());
  CHECK(!scene.editing() && w.dispatch_platform_event(late) && dates.draft().empty());
  CHECK(w.dispatch_platform_event(preedit));
  click(w, grid.cell_rect({1, 1}).value());
  key(w, 113);
  CHECK(scene.editing() && w.dispatch_platform_event(late));
  key(w, 13);
  CHECK(f.settle(w) && grid.cell_text({1, 1}) == "Resized");

  // A different window's next commit belongs to that window.
  key(w, 113);
  CHECK(scene.editing() && w.dispatch_platform_event(preedit));
  key(w, 'F', true);
  CHECK(!scene.editing() && f.workspace.windows.size() == 2);
  auto child = f.app.window(f.workspace.windows.at(2)).value();
  CHECK(f.settle(child));
  key(child, 113);
  CHECK(scene.editing() && child.dispatch_platform_event(
      ImeComposition{.phase = ImeCompositionPhase::commit, .text = "新窗口"}));
  key(child, 13);
  CHECK(f.settle(child) && grid.cell_text({1, 1}) == "新窗口");
  click(w, dates.field_rect().value());
  CHECK(w.dispatch_platform_event(late) && dates.draft().empty());

  // Accessibility actions bypass Scene::handle_event. A render must still
  // publish a committed range to the grid in the other window.
  const auto invoke = [&](std::string_view prefix) {
    const auto frame = observer.latest(w);
    if (!frame) return false;
    const auto n = std::ranges::find_if(frame->nodes, [&](const auto& node) {
      return node.role == AccessibilityRole::button && node.name.starts_with(prefix);
    });
    if (n == frame->nodes.end() || !n->element_id) return false;
    const bool sent = w.dispatch_platform_event(AccessibilityActionRequested{
        .kind = AccessibilityActionKind::invoke, .element_id = n->element_id->value});
    w.draw_frame();
    return sent;
  };
  CHECK(invoke("2024年2月28日") && grid.row_count() == 4096);
  CHECK(invoke("2024年2月29日") && f.settle(child));
  CHECK(grid.row_count() == 16 && grid.cell_text({0, 0}) == "465" && !grid.selection());

  // Unmodified shortcuts belong to the focused table, not the calendar
  // or the dock. Exercise the floating owner with a real filtered page.
  child.dispatch_window_focus(true);
  click(child, grid.cell_rect({2, 0}).value());
  const auto filtered = grid.query();
  const GridKey record{467, 1};
  key(w, 'S');
  key(w, 'M');
  CHECK(grid.query() == filtered && grid.key_at({2, 0}) == record);
  key(child, 'S');
  CHECK(f.settle(child) && grid.query().filter == filtered.filter && grid.query().descending);
  CHECK(grid.selection()->active == record && grid.cell_text({13, 0}) == "467");
  key(child, 'M');
  CHECK(f.settle(child) && grid.active()->column == 1 && grid.cell_text({13, 1}) == "467");
  key(child, 'M', false, true);
  CHECK(f.settle(child) && grid.active()->column == 0 && f.workspace.windows.size() == 2);

  const auto sorted = grid.query();
  key(child, 13, true);
  CHECK(f.settle(child) && f.workspace.session.layout().windows.at(2).maximized && grid.query() == sorted);
  key(child, 'M', true);
  CHECK(f.workspace.windows.size() == 1 && !child.active() && f.settle(w));
  CHECK(grid.query() == sorted && grid.selection()->active == record && grid.cell_text({13, 0}) == "467");
}
