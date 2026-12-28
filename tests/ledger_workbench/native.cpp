// Native windows, injected events. Never uses the OS clipboard or physical input.
#include "../../examples/ledger_workbench/panels.hpp"
#include "../../examples/dock/workspace.hpp"
#include "cgpui/dock/persistence.hpp"
#include "cgpui/prelude.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <string_view>
#include <utility>

namespace {
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
using namespace cgpui;
using namespace lab::dock;

struct OwnedFile {
  fs::path path;
  ~OwnedFile() {
    std::error_code ignored;
    fs::remove(path, ignored);
  }
};

Point center(Rect r) {
  return {r.origin.x + r.size.width / 2, r.origin.y + r.size.height / 2};
}

constexpr DateRange dates{{2024, 2, 28}, {2024, 2, 29}};
constexpr GridKey selected{467, 2}; // 8 records/day, Jan 1 starts at 1.

struct Probe {
  explicit Probe(const fs::path& path) : panels(path) {}
  lab::workbench::Panels panels;
  Workspace workspace{native_desktop(), &panels};
  std::unique_ptr<Scene> main = make_workspace(workspace);
  std::unique_ptr<FrameObserver> observer;
  RendererBackend backend{};
  std::string_view expected_system;
  std::string_view phase = "start";
  std::string snapshot;
  RuntimeDiagnosticsSnapshot baseline;
  std::size_t reads = 0;
  std::size_t requested = 0;
  Clock::time_point start;
  Clock::time_point commit;
  int frames = 0;
  bool busy = false;

  bool account(std::size_t row, std::string_view text) const {
    const auto& grid = panels.ledger.grid;
    return grid.selection() && grid.selection()->active == selected && grid.active() &&
        grid.active()->row == row && grid.active()->column == 1 &&
        grid.cell_text({row, 0}) == "467" && grid.cell_text({row, 1}) == text;
  }

  bool child(const ViewContext& cx, const FrameSample& frame) {
    const auto& layout = workspace.session.layout();
    auto* scene = dynamic_cast<Scene*>(cx.runtime.find_view(cx.view_id));
    const auto owner = workspace.windows.find(layout.window_of(layout.group_of(102)));
    if (!scene || workspace.windows.size() != 2 || layout.windows.size() != 2 ||
        owner == workspace.windows.end() || owner->second != cx.window_runtime_id ||
        std::ranges::count(frame.nodes, AccessibilityRole::tab, &NodeSample::role) != 1) return false;
    // TestContext targets the root. Route through the actual additional
    // view and its own context, never through a detached copy of the grid.
    const auto send = [&](PlatformEvent event) { return scene->handle_event(event, cx).consumed; };
    auto& ledger = panels.ledger;
    const auto& grid = ledger.grid;
    if (phase == "float") {
      const auto first = grid.cell_rect({0, 0});
      if (!first || !account(2, "Account 467")) return false;
      const Point header{center(*first).x, first->origin.y - 14};
      phase = "sorted";
      return send(PointerButton{MouseButton::left, true, 1, header}) &&
             send(PointerButton{MouseButton::left, false, 1, header});
    }
    if (!grid.query().descending || grid.query().sort_by != 1) return false;
    if (phase == "sorted") {
      if (!account(13, "Account 467")) return false;
      reads = ledger.page_reads();
      requested = grid.metrics().requested_cells;
      phase = "edit";
      return send(KeyboardKey{.key_code = 113});
    }
    if (phase == "edit") {
      phase = "commit";
      return ledger.editing() && send(TextInput{.text = "Reconciled"}) &&
             send(KeyboardKey{.key_code = 13});
    }
    if (phase != "commit" || ledger.editing() || ledger.page_reads() != reads ||
        grid.metrics().requested_cells != requested ||
        !account(13, "Reconciled")) return false;
    phase = "return";
    if (!send(KeyboardKey{.key_code = 'M', .modifiers = {.control = true}})) return false;
    Window(cx.runtime, cx.runtime.root_window_runtime_id()).request_render();
    return true;
  }

  bool step(const ViewContext& cx) {
    if (++frames == 1)
      (void)cx.schedule_timer(35'000, [](const ViewContext& root) { root.application.quit(); });
    const auto frame = observer->latest(cx.window_runtime_id);
    const auto& layout = workspace.session.layout();
    if (frames > 500 || !frame || frame->backend.backend != backend || !layout.valid()) return false;
    const bool primary = cx.window_runtime_id == cx.runtime.root_window_runtime_id();
    const bool floating = phase == "float" || phase == "sorted" || phase == "edit" || phase == "commit";
    if (primary == floating) return true; // Only advance on the window hosting the ledger.
    auto& ledger = panels.ledger;
    if (!ledger.ready || ledger.data.pages.failed()) return false;
    if (!ledger.settled()) return true;
    const auto& grid = ledger.grid;
    const auto& picker = panels.picker;
    const auto ms = [](Clock::time_point begin) {
      return std::chrono::duration<double, std::milli>(Clock::now() - begin).count();
    };
    auto input = cx.test_context();
    const auto click = [&](std::optional<Rect> rect, std::string_view next) {
      if (!rect) return false;
      phase = next;
      input.dispatch_pointer_button(MouseButton::left, true, center(*rect));
      input.dispatch_pointer_button(MouseButton::left, false, center(*rect));
      return true;
    };
    if (phase == "start") {
      if ((!expected_system.empty() && expected_system != system_name(workspace.system)) ||
          main->host.panes().size() != 2 || picker.value() || grid.row_count() != 4096) return false;
      baseline = cx.runtime.diagnostics_snapshot();
      snapshot = encode_dock_layout(workspace.snapshot());
      reads = ledger.page_reads();
      requested = grid.metrics().requested_cells;
      std::cout << frame->backend.adapter_name << " software=" << frame->backend.software_adapter
                << " scale=" << frame->scale.value << " system=" << system_name(workspace.system)
                << " run_to_data_ms=" << ms(start) << " first_file_cells=" << reads
                << " first_resident=" << grid.metrics().resident_cells
                << " first_nodes=" << frame->nodes.size() << '\n';
      return !snapshot.empty() && click(picker.day_rect(dates.first), "anchor");
    }
    if (phase == "anchor") {
      if (reads != ledger.page_reads() || requested != grid.metrics().requested_cells) return false;
      commit = Clock::now();
      return picker.anchor() == dates.first && !picker.value() && grid.row_count() == 4096 &&
             click(picker.day_rect(dates.last), "filtered");
    }
    if (picker.value() != dates || picker.anchor() || grid.row_count() != 16) return false;
    if (floating) return child(cx, *frame);
    if (phase == "filtered") {
      std::cout << "filter_to_data_ms=" << ms(commit) << " anchor_reads=0 filter_file_cells="
                << ledger.page_reads() - reads << " cached=" << ledger.cached_cells() << '\n';
      return grid.cell_text({0, 0}) == "465" && grid.key_at({15, 0}) == GridKey{480, 1} &&
             click(grid.cell_rect({2, 1}), "selected");
    }
    if (phase == "selected") {
      if (!account(2, "Account 467")) return false;
      phase = "float";
      input.dispatch_keystroke({.key_code = 'F', .modifiers = {.control = true}});
      return layout.windows.size() == 2 && layout.window_of(layout.group_of(102)) != dock_main;
    }
    const auto now = cx.runtime.diagnostics_snapshot();
    if (now.runtime_window_record_count != baseline.runtime_window_record_count ||
        now.active_runtime_window_count != baseline.active_runtime_window_count ||
        now.retired_native_child_window_count != baseline.retired_native_child_window_count) {
      // Give the compositor a chance to retire the child between samples.
      (void)cx.schedule_timer(10, [](const ViewContext& root) { root.request_render(); });
      return true;
    }
    if (!account(13, "Reconciled") || workspace.windows.size() != 1 ||
        layout.window_of(layout.group_of(102)) != dock_main || !grid.query().descending) return false;
    if (phase == "return") {
      auto original = decode_dock_layout(snapshot);
      phase = "restore";
      return main->host.panes().size() == 1 && original && workspace.restore(std::move(*original));
    }
    if (phase != "restore" || main->host.panes().size() != 2 || !layout.group_of(101) ||
        layout.group_of(101) == layout.group_of(102) || encode_dock_layout(layout) != snapshot ||
        !std::ranges::any_of(frame->nodes, [](const NodeSample& node) {
          return node.role == AccessibilityRole::list_item && node.value == "Reconciled";
        })) return false;
    std::cout << "ledger.workbench input=injected rows=4096->16 id=467 float=ok sort=ok edit_reads=0"
              << " return=command restore=ok records=" << now.runtime_window_record_count
              << " frames=" << frames << std::endl;
    phase = "done";
    return false;
  }
};
} // namespace

int main(int argc, char** argv) {
  if (argc != 2 && (argc != 4 || std::string_view(argv[2]) != "--system")) return 2;
  const std::string_view name = argv[1];
  if (name != "dx12" && name != "vulkan" && name != "metal") return 2;
  const auto path = fs::temp_directory_path() / ("cgpui-workbench-" +
      std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  if (!lab::grid::Ledger::create(path, 4096)) return 3;
  OwnedFile cleanup{path};
  Probe probe(path);
  probe.backend = name == "dx12" ? RendererBackend::dx12 :
                  name == "vulkan" ? RendererBackend::vulkan : RendererBackend::metal;
  if (argc == 4) probe.expected_system = argv[3];
  auto app = Application::create();
  if (!app) return 3;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("ledger.workbench").size(1200, 700).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    probe.workspace.attach(cx);
    probe.observer = std::make_unique<FrameObserver>(cx.runtime);
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      if (probe.busy) {
        // Wayland can present the child's only frame synchronously inside
        // Ctrl+F. Sample after dispatch, not during the parent transition.
        if (probe.phase == "float" && frame.window_runtime_id != frame.runtime.root_window_runtime_id())
          (void)frame.schedule_timer(1, [](const ViewContext& child) { child.request_render(); });
        return;
      }
      probe.busy = true;
      if (!probe.step(frame)) frame.application.quit();
      probe.busy = false;
    });
  };
  probe.start = Clock::now();
  const auto result = app->run(*probe.main, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
  if (!result && probe.phase == "done") return 0;
  std::cerr << "ledger.workbench failed phase=" << probe.phase << " frames=" << probe.frames
            << " windows=" << probe.workspace.windows.size() << " status=" << probe.panels.ledger.status() << '\n';
  return 4;
}
