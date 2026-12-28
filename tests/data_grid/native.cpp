// Opt-in desktop probe, driven by injected events rather than hardware input.
#include "../../examples/data_grid/scene.hpp"
#include "cgpui/prelude.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <algorithm>
#include <iostream>

namespace {
using namespace cgpui;

enum class Phase { start, capture, last, sort, first, scroll, done };

struct Probe {
  bool reuse = true;
  std::unique_ptr<lab::grid::Scene> scene;
  std::unique_ptr<FrameObserver> observer;
  RendererBackend backend{};
  Phase phase = Phase::start;
  CaptureTicket ticket;
  std::vector<double> scroll_layout;
  std::vector<double> scroll_render;
  std::size_t peak_cells = 0;
  std::size_t peak_nodes = 0;
  double previous_y = 0;
  std::size_t previous_reads = 0;
  int frames = 0;

  bool step(const ViewContext& cx) {
    auto& grid = scene->grid;
    const auto m = grid.metrics();
    const auto frame = observer->latest(cx.window_runtime_id);
    if (++frames > 200 || !frame || frame->backend.backend != backend || !scene->ready ||
        !m.resident_cells || m.resident_cells != m.visible_columns * m.visible_rows ||
        m.resident_cells > 300 || m.requested_cells != scene->data.reads ||
        std::ranges::count(frame->nodes, AccessibilityRole::list_item, &NodeSample::role) !=
            static_cast<std::ptrdiff_t>(m.resident_cells)) return false;
    peak_cells = std::max(peak_cells, m.resident_cells);
    peak_nodes = std::max(peak_nodes, frame->nodes.size());
    auto input = cx.test_context();
    if (phase == Phase::start) {
      if (m.requests != 1 || m.requested_cells != m.resident_cells) return false;
      std::cout << frame->backend.adapter_name << " software=" << frame->backend.software_adapter
                << " scale=" << frame->scale.value << " viewport=" << frame->viewport.width << "x"
                << frame->viewport.height << " first_cells=" << m.resident_cells
                << " first_layout_ms=" << scene->layout_ms
                << " first_renderer_ms=" << frame->statistics.frame_time_ms << '\n';
      phase = Phase::capture;
      ticket = observer->request_capture(cx.runtime, cx.window_runtime_id);
      return true;
    }
    if (phase == Phase::capture) {
      if (ticket.status() == CaptureStatus::pending) return true;
      const auto pixels = ticket.pixels();
      if (!pixels || m.requests != 1) return false;
      const auto sample = [&](float x, float y) {
        return pixels->pixel_rgba8(static_cast<unsigned>(x * pixels->width / frame->viewport.width),
                                   static_cast<unsigned>(y * pixels->height / frame->viewport.height));
      };
      const auto first = grid.cell_rect({0, 0});
      if (!first) return false;
      const auto x = first->origin.x + 8;
      const auto border = sample(x, first->origin.y + 1);
      const auto inside = sample(x, first->origin.y + 6);
      if (!border || !inside || border == inside) return false;
      phase = Phase::last;
      input.dispatch_keystroke({.key_code = 35, .modifiers = {.control = true}});
      return true;
    }
    if (phase == Phase::last) {
      if (!grid.active() || grid.active()->column != 999 || grid.active()->row != 999'999 ||
          !grid.cell_rect(*grid.active()) || grid.cell_text({999'999, 0}) != "REC-1000000" ||
          grid.cell_text({0, 0}) != "REC-1") return false;
      phase = Phase::sort;
      input.dispatch_pointer_button(MouseButton::left, true, {100, 72});
      input.dispatch_pointer_button(MouseButton::left, false, {100, 72});
      return true;
    }
    if (phase == Phase::sort) {
      if (grid.query().sort_by != 1 || !grid.selection() ||
          grid.selection()->active.row != 1'000'000 || grid.selection()->active.column != 1000)
        return false;
      phase = Phase::first;
      input.dispatch_keystroke({.key_code = 36, .modifiers = {.control = true}});
      return true;
    }
    if (phase == Phase::first) {
      if (m.scroll_y || m.scroll_x || !grid.active() || grid.active()->row || grid.active()->column)
        return false;
      phase = Phase::scroll;
      previous_reads = m.requested_cells;
    } else if (phase == Phase::scroll) {
      if (m.scroll_y <= previous_y || !grid.cell_rect({0, 0})) return false;
      const auto expected = reuse ? 3 * m.visible_columns : m.resident_cells;
      if (m.requested_cells - previous_reads != expected) return false;
      previous_reads = m.requested_cells;
      previous_y = m.scroll_y;
      scroll_layout.push_back(scene->layout_ms);
      scroll_render.push_back(frame->statistics.frame_time_ms);
      if (scroll_layout.size() == 100) {
        std::ranges::sort(scroll_layout);
        std::ranges::sort(scroll_render);
        std::cout << "grid.billion input=injected pixels=ok steps=100 reuse=" << reuse
                  << " peak_cells=" << peak_cells
                  << " peak_nodes=" << peak_nodes << " reads=" << m.requested_cells
                  << " blocks=" << m.requests << " layout_p95_ms=" << scroll_layout[94]
                  << " renderer_p95_ms=" << scroll_render[94] << std::endl;
        phase = Phase::done;
        return false;
      }
    }
    input.dispatch_pointer_scroll({0, -1}, {400, 300});
    return true;
  }
};
} // namespace

int main(int argc, char** argv) {
  if (argc != 2 && (argc != 3 || std::string_view(argv[2]) != "--whole-block")) return 2;
  Probe probe;
  probe.reuse = argc == 2;
  probe.scene = lab::grid::make_billion(probe.reuse);
  const std::string_view name = argv[1];
  if (name == "dx12") probe.backend = RendererBackend::dx12;
  else if (name == "vulkan") probe.backend = RendererBackend::vulkan;
  else if (name == "metal") probe.backend = RendererBackend::metal;
  else return 2;
  auto app = Application::create();
  if (!app) return 3;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("grid.billion").size(1160, 720).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    probe.observer = std::make_unique<FrameObserver>(cx.runtime);
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      if (!probe.step(frame)) frame.application.quit();
    });
  };
  const auto result = app->run(*probe.scene, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
  if (!result && probe.phase == Phase::done) return 0;
  std::cerr << "grid.billion failed phase=" << static_cast<int>(probe.phase)
            << " frames=" << probe.frames << '\n';
  return 4;
}
