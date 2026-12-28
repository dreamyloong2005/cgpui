// Opt-in successful-frame accounting; no capture or physical input.
#include "../../examples/charts/scene.hpp"
#include "../support/native_probe_frames.hpp"
#include "../support/native_probe_surface.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "transfer_report.hpp"
#include "transfer_view.hpp"

#include <chrono>
#include <memory>

namespace charts_transfer {
using namespace cgpui;
using native_probe::Result;
using Clock = std::chrono::steady_clock;

struct Probe {
  Workload load;
  std::string_view backend, system;
  lab::charts::Scene scene;
  std::unique_ptr<FrameObserver> observer;
  Report report;
  std::size_t steps = 0;
  FrameKey expected;
  RendererBackendInfo device;
  float scale = 0;
  charts::Metrics before;
  Clock::time_point start, updated;
  enum class Phase { initial, baseline, measuring } phase = Phase::initial;

  Result fail(std::string_view reason) const {
    std::cerr << "charts.transfer failed mode=" << load.name << " step=" << steps << ": " << reason << '\n';
    return Result::failed;
  }

  Result step(const ViewContext& cx) {
    const auto end = Clock::now();
    const auto frame = observer->latest(cx.window_runtime_id);
    if (!frame || !scene.ready || !frame->ui_timings || frame->statistics.frame_index != cx.frame_index ||
        native_probe::backend_name(frame->backend.backend) != backend ||
        native_probe::system_of(cx, cx.window_runtime_id) != system) return fail("surface, renderer or timing");
    auto& chart = scene.chart;
    const auto m = chart.metrics();
    const auto bytes = m.width * m.height * 4;
    const auto quads = load.compact ? frame->statistics.image_command_count : 1;
    if (phase == Phase::initial) {
      device = frame->backend;
      scale = frame->scale.value;
      expected = frame->key;
      if (scale <= 0 || !bytes || m.uploads != 1 || !payload(load.compact, m.bytes, m) ||
          !submitted(frame->statistics, m.bytes, quads) ||
          (load.frozen && !chart.viewport().show(history))) return fail("first image or viewport");
      phase = Phase::baseline;
    } else {
      const auto count = initial + (load.append ? steps * batch : 0);
      const charts::Range full{0, static_cast<double>(count - 1)};
      if (frame->key != expected || frame->scale.value != scale || !native_probe::same_device(device, frame->backend) ||
          frame->backend.device_generation != device.device_generation || m.width != before.width ||
          m.height != before.height || scene.signal.size() != count || chart.viewport().domain() != full ||
          chart.viewport().visible() != (load.frozen ? history : full)) return fail("sequence, device or range");
      if (phase == Phase::baseline) {
        if (!submitted(frame->statistics, load.frozen ? bytes : 0, quads) ||
            m.uploads != before.uploads + load.frozen || m.bytes != before.bytes + (load.frozen ? bytes : 0) ||
            m.visible != (load.frozen ? 250'000 : count))
          return fail("baseline");
        phase = Phase::measuring;
      } else {
        if (!requested(load, before, m, count) || !submitted(frame->statistics, m.bytes - before.bytes, quads))
          return fail("image request, draw or renderer work");
        if (steps > warmup) {
          using std::chrono::duration_cast;
          using std::chrono::nanoseconds;
          report.record(steps - warmup - 1, *frame, duration_cast<nanoseconds>(end - start).count(),
                        duration_cast<nanoseconds>(updated - start).count(), m.bytes - before.bytes);
        }
        if (steps == warmup + rounds) {
          std::cout << "charts.transfer mode=" << load.name << " system=" << system << " backend=" << backend
                    << " software=" << device.software_adapter << " scale=" << scale << " plot=" << m.width << 'x'
                    << m.height << " points=" << count << " visible=" << m.visible << " warmup=" << warmup
                    << " rounds=" << rounds << " clock=cpu_wall endpoint=after_frame gpu_time=0 physical_input=0"
                    << " adapter=" << device.adapter_name << '\n';
          report.print(backend == "metal", load.compact);
          return Result::passed;
        }
      }
    }
    ++expected.present_sequence;
    before = m;
    if (phase == Phase::measuring) {
      ++steps;
      start = Clock::now();
      if (load.append && !scene.append_signal(batch)) return fail("append");
      if (load.replay) chart.request_upload();
      updated = Clock::now();
    }
    cx.request_render();
    return Result::pending;
  }
};
} // namespace charts_transfer

int main(int argc, char** argv) try {
  using namespace cgpui;
  using namespace charts_transfer;
  if (argc != 4) {
    std::cerr << "Usage: lab_charts_transfer BACKEND SYSTEM idle|replay|history|history_replay|full|compact\n";
    return 2;
  }
  const std::string_view backend = argv[1], system = argv[2];
  const auto item = std::ranges::find(workloads, std::string_view(argv[3]), &Workload::name);
  if (item == std::end(workloads) ||
      (backend != "dx12" && backend != "vulkan" && backend != "metal") ||
      (system != "win32" && system != "x11" && system != "wayland" && system != "cocoa")) return 2;
  Probe probe{*item, backend, system};
  probe.scene.chart.set_compact_uploads(item->compact);
  native_probe::Frames frames;
  auto app = Application::create();
  if (!app) return 3;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("Chart transfer").size(1160, 660).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    probe.observer = std::make_unique<FrameObserver>(cx.runtime);
    probe.observer->set_ui_timing(true);
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      if (frames.finished_now([&] { return probe.step(frame); })) frame.application.quit();
    });
    const auto timer = cx.runtime.schedule_timer(45'000, [](const ViewContext& frame) {
      std::cerr << "charts.transfer timeout\n";
      frame.application.quit();
    });
    if (!timer.value) app->platform_application().quit();
  };
  TransferView view(probe.scene);
  const auto rc = app->run(view, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
  return !rc && frames.passed() ? 0 : 4;
} catch (const std::exception& e) {
  std::cerr << "charts.transfer: " << e.what() << '\n';
  return 4;
}
