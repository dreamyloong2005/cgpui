// Opt-in desktop probe. Keyboard and pointer events are injected; preedit
// and commit are sent directly to the view. No OS clipboard or IME is used.
#include "../../examples/data_grid/ledger.hpp"
#include "../../examples/data_grid/ledger_scene.hpp"
#include "cgpui/prelude.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <algorithm>
#include <chrono>
#include <iostream>

namespace {
using namespace cgpui;
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

struct OwnedFile {
  fs::path path;
  ~OwnedFile() {
    std::error_code ignored;
    fs::remove(path, ignored);
  }
};

enum class Phase { start, edit, saved, sorted, undone, home, end, first, scroll, done };

struct Probe {
  lab::grid::LedgerScene scene;
  RendererBackend backend;
  std::unique_ptr<FrameObserver> observer;
  Phase phase = Phase::start;
  Clock::time_point started;
  std::vector<double> layout_ms, renderer_ms, settled_ms;
  std::size_t frames = 0, reads = 0, requested = 0;
  std::size_t peak_cells = 0, peak_cached = 0, peak_nodes = 0;

  bool account(std::size_t row, std::string_view name) const {
    const auto& grid = scene.grid;
    return grid.selection() && grid.selection()->active == GridKey{1, 2} &&
           grid.active() && grid.active()->row == row && grid.active()->column == 1 &&
           grid.cell_text({row, 0}) == "1" && grid.cell_text({row, 1}) == name;
  }

  bool step(const ViewContext& cx) {
    const auto elapsed = std::chrono::duration<double, std::milli>(Clock::now() - started).count();
    if (++frames == 1)
      (void)cx.schedule_timer(45'000, [](const ViewContext& cx) { cx.application.quit(); });
    const auto frame = observer->latest(cx.window_runtime_id);
    const auto& grid = scene.grid;
    const auto m = grid.metrics();
    if (!frame || frame->backend.backend != backend || !scene.ready || scene.data.pages.failed() ||
        !m.resident_cells || m.resident_cells != m.visible_columns * m.visible_rows ||
        m.resident_cells > 300 || scene.cached_cells() > 16 * 32 * 5) return false;
    peak_cells = std::max(peak_cells, m.resident_cells);
    peak_cached = std::max(peak_cached, scene.cached_cells());
    peak_nodes = std::max(peak_nodes, frame->nodes.size());
    if (!scene.settled()) return true;
    auto input = cx.test_context();
    const auto ctrl = [&](unsigned key) {
      input.dispatch_keystroke({.key_code = key, .modifiers = {.control = true}});
    };
    switch (phase) {
      case Phase::start:
        reads = scene.page_reads();
        requested = m.requested_cells;
        if (grid.row_count() != 4096 || !account(0, "Account 1") ||
            reads != 32 * 5 || grid.query().sort_by != 1 || grid.query().descending) return false;
        std::cout << frame->backend.adapter_name << " software=" << frame->backend.software_adapter
                  << " scale=" << frame->scale.value << " viewport=" << frame->viewport.width << "x"
                  << frame->viewport.height << " first_cells=" << m.resident_cells
                  << " first_file_cells=" << reads << " first_layout_ms=" << scene.layout_ms
                  << " first_renderer_ms=" << frame->statistics.frame_time_ms
                  << " run_to_data_ms=" << elapsed << '\n';
        phase = Phase::edit;
        input.dispatch_keystroke({.key_code = 113}); // F2
        return true;
      case Phase::edit:
        if (!scene.editing()) return false;
        if (!scene.handle_event(ImeComposition{ImeCompositionPhase::update, "zhong"}, cx).consumed ||
            !scene.handle_event(ImeComposition{ImeCompositionPhase::commit, "中文"}, cx).consumed)
          return false;
        phase = Phase::saved;
        input.dispatch_keystroke({.key_code = 13});
        return true;
      case Phase::saved:
        if (scene.editing() || !account(0, "中文") ||
            scene.page_reads() != reads || m.requested_cells != requested) return false;
        phase = Phase::sorted;
        input.dispatch_pointer_button(MouseButton::left, true, {100, 72});
        input.dispatch_pointer_button(MouseButton::left, false, {100, 72});
        return true;
      case Phase::sorted:
        if (grid.query().sort_by != 1 || !grid.query().descending || !account(4095, "中文"))
          return false;
        reads = scene.page_reads();
        requested = m.requested_cells;
        phase = Phase::undone;
        ctrl('Z');
        return true;
      case Phase::undone:
        if (!account(4095, "Account 1") ||
            scene.page_reads() != reads || m.requested_cells != requested) return false;
        phase = Phase::home;
        ctrl(36);
        return true;
      case Phase::home:
      case Phase::first:
        if (!grid.active() || grid.active()->row || grid.active()->column || m.scroll_y ||
            grid.cell_text({0, 0}) != "4096" || grid.cell_text({0, 1}) != "Account 4096") return false;
        if (phase == Phase::home) {
          phase = Phase::end;
          ctrl(35);
          return true;
        }
        phase = Phase::scroll;
        break;
      case Phase::end:
        if (!grid.active() || grid.active()->row != 4095 || grid.active()->column != 4 ||
            grid.cell_text({4095, 4}) != "Batch 1") return false;
        phase = Phase::first;
        ctrl(36);
        return true;
      case Phase::scroll: {
        const auto top = grid.hit_test({100, 91});
        const auto row = (layout_ms.size() + 1) * 3;
        if (!top || top->row != row || top->column ||
            grid.cell_text(*top) != std::to_string(4096 - row)) return false;
        layout_ms.push_back(scene.layout_ms);
        renderer_ms.push_back(frame->statistics.frame_time_ms);
        settled_ms.push_back(elapsed);
        if (layout_ms.size() == 100) {
          if (scene.page_reads() <= reads || scene.page_reads() >= 4096 * 5) return false;
          std::ranges::sort(layout_ms);
          std::ranges::sort(renderer_ms);
          std::ranges::sort(settled_ms);
          std::cout << "grid.ledger input=injected edit=ok undo=ok edit_reads=0 steps=100"
                    << " frames=" << frames << " peak_cells=" << peak_cells
                    << " peak_cached=" << peak_cached << " peak_nodes=" << peak_nodes
                    << " reads=" << m.requested_cells << " file_cells=" << scene.page_reads()
                    << " layout_p95_ms=" << layout_ms[94] << " renderer_p95_ms=" << renderer_ms[94]
                    << " scroll_to_data_p95_ms=" << settled_ms[94] << std::endl;
          phase = Phase::done;
          return false;
        }
        break;
      }
      case Phase::done: return false;
    }
    started = Clock::now();
    input.dispatch_pointer_scroll({0, -1}, {400, 300});
    return true;
  }
};
} // namespace

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  RendererBackend backend;
  const std::string_view name = argv[1];
  if (name == "dx12") backend = RendererBackend::dx12;
  else if (name == "vulkan") backend = RendererBackend::vulkan;
  else if (name == "metal") backend = RendererBackend::metal;
  else return 2;
  const auto path = fs::temp_directory_path() /
      ("cgpui-page-probe-" + std::to_string(Clock::now().time_since_epoch().count()));
  if (!lab::grid::Ledger::create(path, 4096)) return 3;
  OwnedFile cleanup{path};
  Probe probe{lab::grid::LedgerScene(path), backend};
  auto app = Application::create();
  if (!app) return 3;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("grid.ledger").size(1160, 720).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    probe.observer = std::make_unique<FrameObserver>(cx.runtime);
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      if (!probe.step(frame)) frame.application.quit();
    });
  };
  probe.started = Clock::now();
  const auto result = app->run(probe.scene, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
  if (!result && probe.phase == Phase::done) return 0;
  std::cerr << "grid.ledger failed phase=" << static_cast<int>(probe.phase)
            << " frames=" << probe.frames << " steps=" << probe.layout_ms.size()
            << " status=" << probe.scene.status() << '\n';
  return 4;
}
