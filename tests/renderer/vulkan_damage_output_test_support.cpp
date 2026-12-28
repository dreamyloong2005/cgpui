#include "vulkan_damage_benchmark_test_support.hpp"

#include <iostream>
#include <set>

namespace cgpui_test {

bool write_damage_samples(bool partial, bool mixed, const DamageDevice& device, std::span<const DamageSample> samples) {
  // Defer I/O until the final submission is retired.
  if (samples.size() != damage_warmup + damage_frames) return false;
  std::cout << "damage.begin mode=" << (partial ? "partial" : "full")
      << " luid=" << device.luid << " vendor=" << device.vendor << " software=0"
      << " width=" << damage_width << " height=" << damage_height
      << " warmup=" << damage_warmup << " frames=" << damage_frames << " period=" << damage_period
      << " device=" << device.device << " driver=" << device.driver << " bits=" << device.bits
      << " tick_ps=" << device.tick_ps << " present_mode=" << device.present_mode
      << (mixed ? " mixed=1" : "") << '\n';
  std::set<std::uint32_t> seen;
  unsigned regional = 0;
  for (std::size_t i = 0; i < samples.size(); ++i) {
    const auto& s = samples[i];
    const auto& t = s.timings;
    const auto [origin, size] = s.area;
    std::cout << "damage.frame i=" << i << " image=" << s.image
        << " x=" << origin.x << " y=" << origin.y << " w=" << size.width << " h=" << size.height
        << " reused=" << unsigned(s.reused) << " copies=" << s.copies << " map_bytes=" << s.map_bytes
        << " draws=" << s.draws << " gpu_ns=" << s.gpu_ns << " record_ns=" << t.command_recording_nanoseconds
        << " prepare_ns=" << t.resource_preparation_nanoseconds << " submit_ns=" << t.queue_submission_nanoseconds
        << " wait_ns=" << t.pacing_wait_nanoseconds << " acquire_ns=" << t.image_acquisition_nanoseconds
        << " present_ns=" << t.presentation_nanoseconds << " wall_ns=" << s.wall_ns
        << " interval_ns=" << s.interval_ns << " local_bytes=" << s.memory.local_bytes
        << " nonlocal_bytes=" << s.memory.nonlocal_bytes << " private_bytes=" << s.memory.private_bytes << '\n';
    const bool cold = seen.insert(s.image).second;
    const bool upload = mixed && (i == 10 || i == 30);
    if (!s.gpu_ns || !s.wall_ns || !s.map_bytes || !s.draws || s.copies != unsigned(upload) ||
        (s.reused && (cold || upload)) ||
        origin.x < 0 || origin.y < 0 || !size.width || !size.height ||
        std::uint64_t(origin.x) + size.width > damage_width ||
        std::uint64_t(origin.y) + size.height > damage_height) return false;
    if (size.width != damage_width || size.height != damage_height) {
      if (!partial || cold || s.reused) return false;
      if (i >= damage_warmup) ++regional;
    }
  }
  if (partial && !regional) return false;
  std::cout << "damage.end frames=" << samples.size() << std::endl;
  return bool(std::cout);
}

} // namespace cgpui_test
