// Opt-in native rendering probe. Key and pointer input is injected.
#include "../../examples/charts/scene.hpp"
#include "cgpui/charts/scale.hpp"
#include "cgpui/prelude.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string_view>

namespace {
using namespace cgpui;
using namespace cgpui::charts;

constexpr std::size_t count = 1'000'000, spike = 250'000, picked = 333'333;

struct Probe {
  lab::charts::Scene scene;
  std::unique_ptr<FrameObserver> observer;
  RendererBackend backend{};
  CaptureTicket ticket;
  std::string_view phase = "initial";
  int frames = 0;
  int retries = 0;
  Range full, zoomed, shifted;
  Metrics cached{};

  Point position(std::size_t index, double y) const {
    const auto& chart = scene.chart;
    const auto plot = chart.plot();
    const auto u = Scale(chart.viewport().visible()).unit(scene.signal.at(index).x);
    const auto v = Scale(chart.y_range()).unit(y);
    return {static_cast<float>(plot.origin.x + u * plot.size.width),
            static_cast<float>(plot.origin.y + (1 - v) * plot.size.height)};
  }

  bool readback() const {
    const auto image = ticket.pixels();
    const auto frame = ticket.frame();
    if (!image || !frame || !image->valid() || frame->backend.backend != backend ||
        frame->viewport.width <= 0 || frame->viewport.height <= 0) return false;
    const double sx = image->width / frame->viewport.width;
    const double sy = image->height / frame->viewport.height;
    // Count rows touched by signal ink. Use hue contrast, not exact bytes:
    // antialiasing and linear/sRGB presentation vary across adapters.
    const auto rows = [&](Point a, Point b) {
      int n = 0;
      for (int y = static_cast<int>(a.y * sy); y <= b.y * sy; ++y) {
        for (int x = static_cast<int>(a.x * sx); x <= b.x * sx; ++x) {
          const auto pixel = image->pixel_rgba8(x, y);
          if (!pixel) return -1;
          const auto [r, g, blue, alpha] = *pixel;
          if (alpha && blue > g + 25 && g > r + 12 && blue > r + 65) {
            ++n;
            break;
          }
        }
      }
      return n;
    };
    auto a = position(spike, 7.8);
    auto b = position(spike, 6.5);
    a.x -= 3;
    b.x += 3;
    const int peak = rows(a, b);
    // A spurious bridge between the two finite runs would cross this strip.
    const int gap = rows(position(560'000, 2.1), position(580'000, -2.1));
    std::cout << "spike_ink_rows=" << peak << " gap_ink_rows=" << gap << '\n';
    return peak > 0 && peak >= (b.y - a.y) * sy * 0.6 && gap == 0;
  }

  bool unchanged(const Metrics& current) const {
    return current.queries == cached.queries && current.builds == cached.builds &&
           current.uploads == cached.uploads && current.bytes == cached.bytes;
  }

  bool step(const ViewContext& cx) {
    if (++frames == 1)
      (void)cx.schedule_timer(35'000, [](const ViewContext& frame) { frame.application.quit(); });
    const auto frame = observer->latest(cx.window_runtime_id);
    if (!frame || frames > 200 || frame->backend.backend != backend) return false;
    auto& chart = scene.chart;
    const auto m = chart.metrics();
    const auto view = chart.viewport().visible();
    if (!m.width || !m.height || !m.vertices || m.vertices > 4 * (m.width + 2)) return false;
    auto input = cx.test_context();
    const auto press = [&](unsigned code, std::string_view next) {
      phase = next;
      input.dispatch_keystroke({.key_code = code});
      return true;
    };
    if (phase == "initial") {
      const auto axis = std::ranges::find(frame->nodes, "Chart", &NodeSample::name);
      if (axis == frame->nodes.end() ||
          std::ranges::find(frame->nodes, "Signal", &NodeSample::name) == frame->nodes.end() ||
          scene.signal.size() != count || scene.signal.at(spike).y != 8 ||
          std::isfinite(scene.signal.at(570'000).y) || m.visible != count ||
          !m.inspected || m.inspected >= count || !m.builds || !m.uploads || !m.bytes) return false;
      std::cout << frame->backend.adapter_name << " software=" << frame->backend.software_adapter
                << " scale=" << frame->scale.value << " bitmap=" << m.width << 'x' << m.height
                << " visible=" << m.visible << " inspected=" << m.inspected
                << " vertices=" << m.vertices << " first_bytes=" << m.bytes
                << " first_renderer_ms=" << frame->statistics.frame_time_ms << '\n';
      full = view;
      cached = m;
      if (axis->focusable && axis->element_id) input.focus(*axis->element_id);
      input.dispatch_pointer_move({-1, -1});
      phase = "capture";
      ticket = observer->request_capture(cx.runtime, cx.window_runtime_id);
      return true;
    }
    if (phase == "capture") {
      if (ticket.status() == CaptureStatus::pending) return true;
      if (!unchanged(m) || !readback()) return false;
      phase = "hover";
    }
    if (phase == "hover") {
      const auto hover = chart.hover();
      const auto raw = scene.signal.at(picked);
      if (!unchanged(m)) return false;
      if (!retries || !hover || hover->index != picked) {
        if (++retries > 5) return false;
        input.dispatch_pointer_move(position(picked, raw.y));
        cx.request_render();
        return true;
      }
      return hover->series == 0 && hover->point == raw && press(38, "zoom");
    }
    if (phase == "zoom") {
      zoomed = view;
      return view.high - view.low < full.high - full.low && m.visible < count && press(39, "pan");
    }
    if (phase == "pan") {
      shifted = view;
      return view.low > zoomed.low && view.high > zoomed.high && press(40, "out");
    }
    if (phase == "out") return view.high - view.low > shifted.high - shifted.low && press(38, "in");
    if (phase == "in") return view != full && press(36, "reset");
    if (phase == "reset") {
      cached = m;
      return view == full && m.visible == count && press(32, "append");
    }
    if (phase == "append") {
      if (scene.signal.size() != count + 4096 || m.visible != count + 4096 ||
          view.high <= full.high || m.uploads <= cached.uploads || m.bytes <= cached.bytes) return false;
      cached = m;
      phase = "idle";
      cx.request_render();
      return true;
    }
    if (phase != "idle" || !unchanged(m)) return false;
    std::cout << "charts.stream input=injected pixels=ok hover_index=" << picked
              << " zoom=ok pan=ok reset=ok visible=" << m.visible << " idle_uploads=0"
              << " queries=" << m.queries << " builds=" << m.builds << " uploads=" << m.uploads
              << " bytes=" << m.bytes << " frames=" << frames << std::endl;
    phase = "done";
    return false;
  }
};
} // namespace

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  Probe probe;
  const std::string_view backend = argv[1];
  if (backend == "dx12") probe.backend = RendererBackend::dx12;
  else if (backend == "vulkan") probe.backend = RendererBackend::vulkan;
  else if (backend == "metal") probe.backend = RendererBackend::metal;
  else return 2;
  auto app = Application::create();
  if (!app) return 3;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("charts.stream").size(1160, 660).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    probe.observer = std::make_unique<FrameObserver>(cx.runtime);
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      if (!probe.step(frame)) frame.application.quit();
    });
  };
  const auto result = app->run(probe.scene, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
  if (!result && probe.phase == "done") return 0;
  std::cerr << "charts.stream failed backend=" << backend << " phase=" << probe.phase
            << " frames=" << probe.frames << " capture=" << static_cast<int>(probe.ticket.status()) << '\n';
  return 4;
}
