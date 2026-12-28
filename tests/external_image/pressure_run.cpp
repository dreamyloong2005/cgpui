#include "pressure.hpp"
#include "../scene3d/process_sample.hpp"
#include "../scene3d/video_memory.hpp"
#include "../support/native_probe_surface.hpp"

#include <iostream>

namespace lab::external {
namespace {
void totals(const Counts& counts) {
  std::cout << " created=" << counts.created << " retired=" << counts.retired
            << " recorded=" << counts.recorded << " polls=" << counts.polls << " errors=" << counts.errors;
}

void times(const char* label, const PressureSample::Times& values) {
  std::cout << ' ' << label << '=' << values[0] << ',' << values[1] << ',' << values[2] << ',' << values[3];
}

bool witness(Scenario& scene, PressureMode mode, unsigned number) {
  PressureSample ignored;
  return pressure_cycle(scene, mode, std::make_shared<Counts>(), number, true, ignored);
}
} // namespace

bool pressure_memory(std::string_view stage, unsigned cycle, const cgpui::RendererBackendInfo& info) {
  using namespace lab::scene3d::probe;
  return print_process_sample(stage, cycle) && print_video_memory(stage, cycle, info.adapter_luid);
}

bool pressure_run(cgpui::Renderer& renderer, PressureMode mode, const cgpui::RendererBackendInfo& info) {
  Scenario scene{renderer};
  if (!witness(scene, mode, 23)) return false;
  auto counts = std::make_shared<Counts>();
  for (unsigned i = 1; i <= 30; ++i) {
    PressureSample ignored;
    if (!pressure_cycle(scene, mode, counts, i, false, ignored)) return false;
  }
  std::cout << "pressure.warmup frames=120 cycles=30";
  totals(*counts);
  std::cout << '\n';
  counts = std::make_shared<Counts>();
  if (!pressure_memory("drained", 0, info)) return false;
  for (unsigned i = 1; i <= 300; ++i) {
    const unsigned number = 1 + (i - 1) % 255;
    PressureSample sample;
    if (!pressure_cycle(scene, mode, counts, number, false, sample)) {
      std::cerr << "Measured cycle " << i << " failed\n";
      return false;
    }
    std::cout << "pressure.cycle cycle=" << i << " number=" << number;
    totals(*counts);
    std::cout << " blocked=" << sample.blocked << " live=" << sample.live
              << " producer_ns=" << sample.producer << " ready_ns=" << sample.ready
              << " host_ns=" << sample.host;
    times("ui_ns", sample.ui);
    times("submit_ns", sample.submit);
    times("present_ns", sample.present);
    std::cout << '\n';
    if (i % 25 == 0 && !pressure_memory("drained", i, info)) return false;
  }
  if (!witness(scene, mode, 197)) return false;
  const auto after = renderer.backend_info();
  if (!native_probe::same_device(info, after) || info.device_generation != after.device_generation)
    return false;
  std::cout << "pressure.end frames=1200 cycles=300";
  totals(*counts);
  std::cout << " generation=" << after.device_generation << '\n';
  return bool(std::cout);
}
} // namespace lab::external
