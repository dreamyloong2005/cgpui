#pragma once

#include "vulkan_damage_memory_test_support.hpp"
#include "vulkan_loader_windows_internal.hpp"

#include <cstdint>
#include <span>

namespace cgpui_test {

inline constexpr unsigned damage_width = 960, damage_height = 540;
inline constexpr unsigned damage_period = 60, damage_warmup = 120, damage_frames = 1200;

struct DamageSample {
  std::uint32_t image = 0;
  VkRect2D area{};
  bool reused = false;
  unsigned copies = 0, draws = 0;
  std::uint64_t map_bytes = 0, gpu_ns = 0, wall_ns = 0, interval_ns = 0;
  cgpui::RendererFrameTimings timings;
  DamageMemory memory{};
};

struct DamageDevice {
  std::uint64_t luid = 0, tick_ps = 0;
  std::uint32_t vendor = 0, device = 0, driver = 0, bits = 0;
  VkPresentModeKHR present_mode = VK_PRESENT_MODE_MAX_ENUM_KHR;
};

// Serial test-process dispatch only. Samples must outlive the trace because
// the next frame's existing pacing fence retires the previous measurement.
class DamageProfiler {
 public:
  explicit DamageProfiler(bool partial);
  ~DamageProfiler();
  DamageProfiler(const DamageProfiler&) = delete;
  DamageProfiler& operator=(const DamageProfiler&) = delete;
  [[nodiscard]] bool ready(const cgpui::RendererBackendInfo& info) const;
  bool start(DamageSample& sample);
  bool finish();
  bool drain();
  [[nodiscard]] bool retired() const;
  [[nodiscard]] DamageDevice device() const;

 private:
  bool installed_ = false;
};

void paint_damage_workload(cgpui::RenderFrame& frame, unsigned index, bool mixed);
bool write_damage_samples(bool partial, bool mixed, const DamageDevice& device, std::span<const DamageSample> samples);
int verify_damage_workload(bool mixed);
int measure_damage_workload(bool partial, bool mixed);
int measure_plain_damage_workload(bool partial, bool mixed);

} // namespace cgpui_test
