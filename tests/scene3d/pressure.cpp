// Explicit real-window probe. No pixel capture or manual fence on the hot path.
#include "image_audit.hpp"
#include "pressure_view.hpp"
#include "probe_loop.hpp"
#include "process_sample.hpp"
#include "video_memory.hpp"
#include "cgpui/prelude.hpp"

#include <charconv>
#include <chrono>
#include <iostream>

namespace {
using namespace cgpui;
using namespace lab::scene3d::probe;
using Step = PressureView::Step;
constexpr Step steps[]{Step::pair, Step::camera, Step::reuse, Step::shrink, Step::replace};
constexpr unsigned waves = 16;
constexpr unsigned frames = waves * std::size(steps);

struct Probe {
  RendererBackend expected;
  unsigned batches;
  ImageAudit audit;
  PressureView view;
  RendererBackendInfo info;
  unsigned batch = 0, position = 0, blanks = 0;
  bool started = false, done = false;

  bool sample(std::string_view stage, bool drained) const {
    return audit.sample(stage, batch, drained) && print_process_sample(stage, batch) &&
           print_video_memory(stage, batch, info.adapter_luid);
  }

  bool step(const ViewContext& cx) {
    const auto backend = cx.renderer.backend_info();
    const auto* stats = cx.renderer.last_frame_diagnostic_snapshot();
    if (backend.backend != expected || !backend.fallback_reason.empty() || !stats ||
        !stats->dropped_resources.empty() || stats->upload_bytes.image_byte_count ||
        !view.submitted(stats->submitted_draws.image_count)) return false;
    if (!started) {
      started = true;
      info = backend;
      std::cout << "adapter=" << info.adapter_name << " software=" << info.software_adapter
                << " generation=" << info.device_generation << " backend=" << int(expected) << '\n';
      if (!sample("initial", true)) return false;
      (void)cx.schedule_timer(30'000 + (batches + 1) * 20'000, stop_probe);
    } else if (info.device_generation != backend.device_generation || info.adapter_luid != backend.adapter_luid) {
      return false;
    }

    if (position == frames) {
      if (!blanks) {
        const auto count = (batch + 1) * waves;
        // DX12 retains one 512 atlas across all waves. Vulkan groups it
        // with the target; Metal never overwrites an in-flight atlas.
        const auto atlases = expected == RendererBackend::dx12 ? count + batch + 1 :
                             count * (expected == RendererBackend::vulkan ? 3 : 4);
        if (!audit.matches({count * 3, count * 3, atlases}) || !sample("live", false)) return false;
        if (batch == batches) {
          done = true; // Quit with live targets. Renderer teardown must retire them.
          return false;
        }
      }
      if (blanks < 4) {
        ++blanks;
        next_probe_frame(cx);
        return view.prepare(Step::empty);
      }
      if (!sample(batch ? "empty" : "warm", true)) return false;
      ++batch;
      position = blanks = 0;
    }
    next_probe_frame(cx);
    return view.prepare(steps[position++ % std::size(steps)]);
  }
};

bool run(Probe& probe) {
  auto app = Application::create();
  if (!app) return false;
  AppRunnerOptions options;
  configure_probe_loop(options);
  options.window = WindowOptions{}.title("scene3d.pressure").size(320, 180).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    cx.runtime.set_error_callback([](const Error& e) { std::cerr << e.message << '\n'; });
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      if (!probe.step(frame)) stop_probe(frame);
    });
  };
  return !app->run(probe.view, [](const auto& surface) { return create_renderer(surface); }, options);
}
} // namespace

int main(int argc, char** argv) {
  const std::string_view name = argc == 3 ? argv[1] : "";
  const auto backend = name == "dx12" ? RendererBackend::dx12 : name == "vulkan" ? RendererBackend::vulkan :
      name == "metal" ? RendererBackend::metal : RendererBackend::unknown;
  const std::string_view number = argc == 3 ? argv[2] : "";
  unsigned batches = 0;
  const auto [end, error] = std::from_chars(number.data(), number.data() + number.size(), batches);
  if (backend == RendererBackend::unknown || error != std::errc{} || end != number.data() + number.size() ||
      !batches || batches > 1024) {
    std::cerr << "Expected lab_scene3d_pressure dx12|vulkan|metal batches(1..1024)\n";
    return 2;
  }
  const auto start = std::chrono::steady_clock::now();
  Probe probe{backend, batches};
  if (!run(probe) || !probe.done || !probe.sample("destroyed", true)) {
    std::cerr << "pressure failed batch=" << probe.batch << " position=" << probe.position
              << " blanks=" << probe.blanks << '\n';
    return 3;
  }
  const auto seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  std::cout << "scene3d.pressure backend=" << name << " warmup_batches=1 batches=" << batches
            << " scene_frames=" << frames * (batches + 1) << " empty_frames=" << 1 + batches * 4
            << " elapsed_s=" << seconds << " captured=0 retirement=ok\n";
}
