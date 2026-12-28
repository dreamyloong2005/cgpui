#include "fixture.hpp"

#include "cgpui/dock/persistence.hpp"

#include <fstream>

int main() {
  Files files;
  {
    Fixture f(files);
    auto w = f.open();
    auto& workspace = f.workspace;
    auto& host = w.root_view_as<lab::dock::Scene>()->host;
    auto& scene = f.panels.ledger;
    auto& grid = scene.grid;
    auto& dates = f.panels.picker;
    const auto& layout = workspace.session.layout();
    const DateRange period{{2024, 2, 28}, {2024, 2, 29}};
    constexpr GridKey account{467, 2};
    CHECK(f.settle(w));
    click(w, dates.day_rect(period.first).value());
    click(w, dates.day_rect(period.last).value());
    CHECK(f.settle(w));
    click(w, grid.cell_rect({2, 1}).value());
    key(w, '1', true, true);
    const auto query = grid.query();
    const auto retained = [&] {
      return dates.value() == period && grid.query() == query && grid.selection() &&
             grid.selection()->active == account && grid.active() && grid.active()->row == 2;
    };
    CHECK(retained());
    w.dispatch_pointer_button(MouseButton::left, true, center(*host.tab_rect(102)));
    w.dispatch_pointer_move({36, 250});
    CHECK(host.preview() && host.preview()->drop.edge == DockEdge::left);
    w.dispatch_pointer_button(MouseButton::left, false, {36, 250});
    CHECK(f.settle(w) && host.panes().front().active == 102 && retained());
    key(w, 'F', true);
    CHECK(workspace.windows.size() == 2 && layout.window_of(layout.group_of(102)) == 2);
    auto child = f.app.window(workspace.windows.at(2)).value();
    w.draw_frame();
    CHECK(f.settle(child) && retained());
    key(w, 'S', true);
    CHECK(workspace.status == "Layout saved");

    // An outside commit must end the floating editor and release its own
    // IME placement, never the date field or the main window's input.
    key(child, 113);
    CHECK(scene.editing() && child.dispatch_platform_event(ImeComposition{.text = "old"}));
    child.draw_frame();
    click(w, dates.day_rect(period.first).value());
    CHECK(scene.editing() && retained());
    click(w, dates.day_rect(period.first).value());
    CHECK(!scene.editing() && f.settle(child) && grid.row_count() == 8);
    click(w, dates.day_rect(period.first).value());
    click(w, dates.day_rect(period.last).value());
    CHECK(f.settle(child) && grid.selection()->active == account);
    CHECK(grid.cell_text({2, 1}) == "Account 467");
    key(child, 113);
    CHECK(child.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit,
                                                       .text = "late"}));
    CHECK(child.dispatch_platform_event(TextInput{"Reconciled"}));
    key(child, 13);
    // Return before draining the worker. Completion must target the new owner.
    auto retired = child.window();
    key(child, 'M', true);
    CHECK(workspace.windows.size() == 1 && !child.active());
    bool redirected = false;
    retired.with_context([&](const ViewContext&) { redirected = true; });
    CHECK(!redirected && f.settle(w) && grid.cell_text({2, 1}) == "Reconciled");
    CHECK(host.panes().size() == 1 && layout.group_of(101) == layout.group_of(102));
    key(w, '1', true);
    CHECK(f.settle(w) && host.panes().size() == 2 && host.panes()[0].active == 101);
    CHECK(dates.value() == period && grid.selection()->active == account);

    // Undo while this row is filtered out; the row now occupying position
    // two must not be edited. Bring the original key back, then redo.
    click(w, dates.day_rect(period.last).value());
    click(w, dates.day_rect(period.last).value());
    CHECK(f.settle(w) && !grid.selection());
    click(w, grid.cell_rect({2, 1}).value());
    key(w, 'Z', true);
    CHECK(f.settle(w) && scene.status() == "Undone" && grid.cell_text({2, 1}) == "Account 475");
    click(w, dates.day_rect(period.first).value());
    click(w, dates.day_rect(period.last).value());
    CHECK(f.settle(w) && grid.cell_text({2, 1}) == "Account 467");
    click(w, grid.cell_rect({2, 1}).value());
    key(w, 'Y', true);
    CHECK(f.settle(w) && grid.cell_text({2, 1}) == "Reconciled");
    key(w, 'O', true);
    CHECK(workspace.windows.size() == 2);
    auto restored = f.app.window(workspace.windows.at(2)).value();
    CHECK(restored.runtime_id() != child.runtime_id() && f.settle(restored));
    CHECK(grid.selection()->active == account && grid.cell_text({2, 1}) == "Reconciled");
    key(w, '0', true);
    CHECK(f.settle(w) && host.panes().size() == 2 && dates.value() == period);
    CHECK(grid.selection()->active == account && !workspace.session.close(101));
  }

  // Only the arrangement is persistent. Start with the grid already floating.
  Fixture f(files);
  auto w = f.open();
  CHECK(f.workspace.windows.size() == 2 && !f.panels.picker.value());
  auto child = f.app.window(f.workspace.windows.at(2)).value();
  CHECK(f.settle(child) && f.panels.ledger.grid.row_count() == 4096);
  key(child, 'M', true);
  CHECK(f.settle(w) && f.panels.ledger.grid.cell_text({0, 1}) == "Account 1");
  const auto foreign = encode_dock_layout(lab::dock::Workspace{}.session.layout());
  std::ofstream(files.layout, std::ios::binary) << foreign;
  key(w, 'O', true);
  CHECK(f.workspace.status == "Cannot restore layout");
  key(w, 'S', true);
  CHECK(f.workspace.status == "Cannot save layout" && std::filesystem::file_size(files.layout) == foreign.size());
}
