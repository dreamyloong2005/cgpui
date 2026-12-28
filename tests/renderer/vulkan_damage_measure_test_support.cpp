#include "vulkan_damage_benchmark_test_support.hpp"
#include "vulkan_damage_overlay_test_support.hpp"
#include "renderer_pixel_test_backend.hpp"
#include "renderer_pixel_test_window.hpp"
#include "../support/frame_wait_test_support.hpp"

#include <chrono>
#include <cstdlib>
#include <vector>

namespace cgpui_test {

int measure_damage_workload(bool partial, bool mixed) {
  using namespace cgpui;
  using Clock = std::chrono::steady_clock;
  if (_putenv_s("CGPUI_VULKAN_PARTIAL_REDRAW", partial ? "1" : "")) return 30;
  std::vector<DamageSample> samples(damage_warmup + damage_frames);
  DamageProfiler profiler(partial);
  RendererPixelTestWindow window(L"CGPUIDamageMeasurement", L"Vulkan damage measurement");
  if (!window.valid()) return 31;
  auto renderer = create_vulkan_renderer({.native_surface = window.surface(),
      .framebuffer_size = window.resize_client(damage_width, damage_height),
      .scale = {1}, .transparent_background = false});
  if (!renderer || !*renderer) return 32;
  const auto info = (*renderer)->backend_info();
  DamageMemorySampler memory;
  if (!validate_pixel_backend_info(RendererBackend::vulkan, info) || info.software_adapter ||
      !profiler.ready(info) || !memory.initialize(info)) return 33;
  Clock::time_point previous{};
  for (unsigned i = 0; i < samples.size(); ++i) {
    pump_messages();
    auto& sample = samples[i];
    if (!profiler.start(sample)) return 34;
    const auto start = Clock::now();
    auto frame = wait_for_test_frame(**renderer);
    if (!frame || !*frame) return 35;
    paint_damage_workload(**frame, i, mixed);
    if (!(*frame)->present()) return 36;
    const auto finish = Clock::now();
    if (!profiler.finish()) return 37;
    sample.wall_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(finish - start).count();
    if (i) sample.interval_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(finish - previous).count();
    previous = finish;
    const auto* diagnostics = (*renderer)->last_frame_diagnostic_snapshot();
    const auto usage = memory.sample();
    if (!diagnostics || diagnostics->timings.saturated || !usage || (*renderer)->last_frame_pixels() ||
        diagnostics->submitted_draws.total_count != sample.draws ||
        (mixed && !damage_overlay_ok(*diagnostics, i))) return 38;
    sample.memory = *usage;
    sample.timings = diagnostics->timings;
  }
  if (!profiler.drain() || !profiler.ready((*renderer)->backend_info())) return 39;
  const auto device = profiler.device();
  renderer->reset();
  if (!profiler.retired()) return 41;
  return write_damage_samples(partial, mixed, device, samples) ? 0 : 40;
}

} // namespace cgpui_test
