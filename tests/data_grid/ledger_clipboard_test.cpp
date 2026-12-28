#include "../../examples/data_grid/ledger_scene.hpp"

#include "cgpui/platform/clipboard.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <chrono>
#include <functional>
#include <iostream>
#include <thread>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using Clock = std::chrono::steady_clock;

struct Fixture {
  std::filesystem::path file;
  ~Fixture() {
    std::error_code error;
    std::filesystem::remove(file, error);
  }
};

struct Service final : cgpui::Clipboard {
  std::function<void()> callback;
  std::optional<std::string> read_text() const override {
    if (callback) callback();
    return "first\tsecond";
  }
  bool write_text(std::string_view) override { return false; }
};
} // namespace

int main() {
  using namespace cgpui;
  using namespace lab::grid;
  const auto path = std::filesystem::temp_directory_path() /
      ("ledger-transfer-" + std::to_string(Clock::now().time_since_epoch().count()));
  CHECK(Ledger::create(path, 64));
  Fixture fixture{path};
  Service service;
  TestApp app;
  auto w = app.open_window(WindowOptions{}.size(1160, 720), std::make_unique<LedgerScene>(path));
  auto& scene = *w.root_view_as<LedgerScene>();
  auto& grid = scene.grid;
  w.window().with_context([&](const WindowRuntimeContext& cx) { cx.runtime.set_clipboard(&service); });
  auto settle = [&] {
    const auto deadline = Clock::now() + std::chrono::seconds(5);
    do {
      app.drain_task_completions();
      w.draw_frame();
      if (scene.settled()) return scene.ready && !scene.data.pages.failed();
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    } while (Clock::now() < deadline);
    return false;
  };
  const auto key = [&](unsigned code) {
    w.dispatch_keystroke({.key_code = code, .modifiers = {.control = code == 'V'}});
  };
  CHECK(settle() && grid.select({0, 1}));
  bool changed = false;
  service.callback = [&] { changed = grid.select({1, 1}); };
  key('V');
  CHECK(changed && settle() && grid.cell_text({0, 1}) == "Account 1" && grid.cell_text({1, 1}) == "Account 2");

  // Reordering a destination column can preserve both the active cell
  // and its display position. A stale two-column paste must not cross it.
  CHECK(grid.select({0, 1}));
  changed = false;
  service.callback = [&] { changed = grid.move_column(2, 3); };
  key('V');
  CHECK(changed && settle() && grid.cell_text({0, 1}) == "Account 1");
  CHECK(grid.move_column(3, 2) && settle());

  service.callback = [&] { key(113); }; // Open a draft while reading TSV.
  key('V');
  CHECK(scene.editing() && settle() && grid.cell_text({0, 1}) == "Account 1");
  service.callback = [&] { key(27); }; // Retire it during a single-field read.
  key('V');
  CHECK(!scene.editing() && settle() && grid.cell_text({0, 1}) == "Account 1");

  service.callback = {};
  key('V');
  CHECK(settle() && grid.cell_text({0, 1}) == "first" && grid.cell_text({0, 2}) == "second");
  return 0;
}
