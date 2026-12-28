#include "../../examples/data_grid/ledger_scene.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <chrono>
#include <fstream>
#include <iostream>
#include <thread>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

namespace {
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
struct OwnedFile {
  fs::path path;
  ~OwnedFile() {
    std::error_code ignored;
    fs::remove(path, ignored);
  }
};
} // namespace

int main() {
  using namespace cgpui;
  using namespace lab::grid;
  const auto path = fs::temp_directory_path() /
      ("cgpui-session-" + std::to_string(Clock::now().time_since_epoch().count()));
  CHECK(Ledger::create(path, 4097));
  OwnedFile cleanup{path};
  TestApp app;
  auto w = app.open_window(WindowOptions{}.size(1160, 720), std::make_unique<LedgerScene>(path));
  w.dispatch_window_focus(true);
  auto& scene = *w.root_view_as<LedgerScene>();
  auto& grid = scene.grid;
  const auto stats = [&] {
    RuntimeDiagnosticsSnapshot result;
    w.window().with_context([&](const auto& cx) { result = cx.diagnostics_snapshot(); });
    return result;
  };
  const auto settle = [&] {
    const auto end = Clock::now() + std::chrono::seconds(5);
    do {
      app.drain_task_completions();
      w.draw_frame();
      if (scene.settled()) {
        const auto s = stats();
        return scene.ready && !scene.data.pages.failed() && s.task_group_count == 1 && !s.task_count;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    } while (Clock::now() < end);
    return false;
  };
  const auto key = [&](unsigned code, bool ctrl = false) {
    w.dispatch_keystroke({.key_code = code, .modifiers = {.control = ctrl}});
  };
  const auto header = [&](float x) {
    w.dispatch_pointer_button(MouseButton::left, true, {x, 72});
    w.dispatch_pointer_button(MouseButton::left, false, {x, 72});
  };
  CHECK(settle() && grid.cell_text({0, 1}) == "Account 1" && scene.page_reads() == 160);
  header(240);
  CHECK(!grid.query().descending && grid.query().sort_by == 1);
  const auto reads = grid.metrics().requested_cells;
  const auto initial = grid.query();
  key(13, true); // Account is editable but not sortable.
  key('S');
  CHECK(grid.query() == initial);
  key(113);
  const auto cell = grid.cell_rect({0, 1});
  CHECK(cell && scene.editing());
  key('M');
  key('W');
  CHECK(w.dispatch_platform_event(TextInput{.text = "mw"}));
  CHECK(scene.editing() && w.dispatch_platform_event(ImeComposition{.text = "zhong"}));
  key('H');
  key('S');
  key(13, true);
  CHECK(scene.editing() && grid.query() == initial && grid.active()->column == 1);
  CHECK(grid.cell_rect({0, 1})->size.width == cell->size.width &&
        grid.cell_rect({0, 1})->size.height == cell->size.height);
  key(13);
  CHECK(scene.editing());
  CHECK(w.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::cancel}));
  key(13);
  CHECK(settle() && grid.cell_text({0, 1}) == "mw");
  key(113);
  CHECK(scene.editing() && w.dispatch_platform_event(ImeComposition{.text = "zhong"}));
  CHECK(w.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "中文"}));
  key(13);
  CHECK(settle() && !scene.editing() && grid.cell_text({0, 1}) == "中文");
  CHECK(scene.page_reads() == 160 && grid.metrics().requested_cells == reads);
  CHECK(app.write_to_clipboard("甲\t乙\r\n丙\t丁"));
  key('V', true);
  CHECK(settle() && grid.cell_text({0, 1}) == "甲" && grid.cell_text({1, 2}) == "丁");
  CHECK(grid.select({1, 2}, true) && app.write_to_clipboard("old"));
  key('C', true);
  CHECK(app.read_from_clipboard() == "甲\t乙\r\n丙\t丁");
  key('Z', true);
  CHECK(settle() && grid.cell_text({0, 1}) == "中文" && grid.cell_text({1, 2}) == "East");
  key('Y', true);
  CHECK(settle() && grid.cell_text({0, 1}) == "甲" && grid.cell_text({1, 2}) == "丁");
  CHECK(grid.select({0, 0}));
  key(113);
  CHECK(!scene.editing() && scene.status() == "Read-only column");
  key('V', true);
  CHECK(settle() && grid.cell_text({0, 1}) == "甲" && grid.cell_text({0, 0}) == "1");
  CHECK(grid.select({0, 4}));
  key('V', true);
  CHECK(settle() && grid.cell_text({0, 4}) == "Batch 1");
  CHECK(grid.select({0, 1}));
  key(113);
  CHECK(scene.editing() && w.dispatch_platform_event(TextInput{.text = "stale"}));
  // A second writer wins after this editor has captured the old revision.
  const GridKey account{1, 2};
  std::vector<GridKey> changed;
  const GridEdit other{account, *scene.data.loaded(account), "Winner"};
  CHECK(scene.data.edits->commit({&other, 1}, changed) == GridCommit::applied);
  key(13);
  CHECK(settle() && scene.status().starts_with("Conflict") && grid.cell_text({0, 1}) == "Winner");
  CHECK(scene.page_reads() == 160 && grid.metrics().requested_cells == reads);

  CHECK(w.dispatch_platform_event(PointerButton{MouseButton::left, true, 2, {248, 102}}));
  CHECK(scene.editing() && w.dispatch_platform_event(ImeComposition{.text = "late"}));
  w.dispatch_pointer_scroll({0, -20}, {240, 110});
  CHECK(!scene.editing() && settle());
  CHECK(grid.select({60, 1}));
  key(113);
  CHECK(scene.editing());
  (void)w.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "迟到"});
  key(13);
  CHECK(settle() && grid.cell_text({60, 1}) == "Account 61");
  key(36, true);
  CHECK(settle() && grid.cell_text({0, 1}) == "Winner");
  CHECK(grid.select({0, 1}));
  key(113);
  CHECK(w.dispatch_platform_event(TextInput{.text = "Moved"}));
  key(13);
  header(100);
  CHECK(settle() && grid.query().descending && grid.active() && grid.active()->row == 4096);
  CHECK(grid.cell_text({4096, 1}) == "Moved" && grid.cell_text({4095, 1}) == "丙");
  CHECK(grid.move_column(1, 3) && settle() && grid.active()->column == 3);
  key('Z', true);
  CHECK(settle() && grid.cell_text({4096, 3}) == "Winner");
  key('F');
  CHECK(settle() && grid.row_count() == 2048 && !grid.active());
  const auto filtered = grid.query();
  key(13, true);
  key('M');
  key('W');
  key('H');
  key('S');
  CHECK(grid.query() == filtered && !grid.active());
  key(35, true);
  CHECK(settle() && grid.cell_text({2047, 3}) == "丙");
  CHECK(grid.select({2047, 0})); // Read-only Record ID can still be sorted.
  key('S');
  CHECK(settle() && grid.query().filter == filtered.filter && !grid.query().descending);
  CHECK(grid.active() && grid.active()->row == 0 && grid.cell_text({0, 0}) == "2");
  CHECK(grid.cell_text({0, 3}) == "丙");
  key(13, true);
  CHECK(settle() && grid.query().descending && grid.cell_text({2047, 3}) == "丙");
  CHECK(grid.select({2047, 4}));
  CHECK(scene.cached_cells() <= 2560 && scene.page_reads() < 4097 * 5);

  // A failed file read must not turn its placeholder into editable data or
  // continually retry in the render loop. Restore our fixture and retry once.
  const auto header_byte = [&](char byte) {
    std::fstream file(path, std::ios::binary | std::ios::in | std::ios::out);
    file.put(byte);
    file.close();
    return file.good();
  };
  CHECK(header_byte('?'));
  key('F');
  CHECK(!settle() && scene.settled() && scene.data.pages.failed());
  CHECK(!stats().task_count);
  const auto failed_reads = scene.page_reads();
  key(113);
  w.draw_frame();
  CHECK(!scene.editing() && scene.page_reads() == failed_reads);
  CHECK(header_byte('C'));
  key('R');
  CHECK(settle() && scene.page_reads() > failed_reads && grid.cell_text({4095, 3}) == "丙");

  // Remove a second panel while both a page read and a write-side undo
  // await delivery on the still-live main window. Neither may redraw it.
  int redraws = 0;
  {
    LedgerScene panel(path);
    w.window().with_context([&](const ViewContext& cx) {
      panel.bind(cx, [&] { ++redraws; });
      WidgetTreeBuilder builder(cx);
      panel.append(cx, builder, {{}, {1160, 630}}, false);
      panel.handle_event(KeyboardKey{.key_code = 'Z', .modifiers = {.control = true}}, cx);
    });
    CHECK(panel.page_reads() == 160 && stats().task_group_count == 2 && stats().task_count == 2);
    const auto end = Clock::now() + std::chrono::seconds(5);
    while (stats().queued_task_count != 2) {
      CHECK(Clock::now() < end);
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
  }
  CHECK(stats().task_group_count == 1 && !stats().task_count && !stats().queued_task_count);
  app.drain_task_completions();
  CHECK(!redraws && settle());
  return 0;
}
