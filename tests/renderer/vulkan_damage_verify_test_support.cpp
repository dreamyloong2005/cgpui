#include "vulkan_damage_benchmark_test_support.hpp"
#include "vulkan_damage_overlay_test_support.hpp"
#include "vulkan_damage_pixel_test_support.hpp"
#include "vulkan_damage_sequence_test_support.hpp"
#include "renderer_pixel_test_support.hpp"

#include <cstdio>
#include <cstdlib>
#include <map>
#include <vector>

namespace cgpui_test {
namespace {
struct Oracle {
  cgpui::RendererBackendInfo adapter;
  std::vector<cgpui::RendererFramePixels> period;
  unsigned regional = 0;
};

struct Slot {
  DamageSequence sequence;
  unsigned previous = 0;
};

int replay(Oracle& oracle, bool partial, bool mixed) {
  using namespace cgpui;
  if (_putenv_s("CGPUI_VULKAN_PARTIAL_REDRAW", partial ? "1" : "") ||
      !ensure_vulkan_windows_loader()) return 10;
  DamageTrace trace;
  RendererPixelTestWindow window(L"CGPUIDamageVerification", L"Vulkan damage verification");
  if (!trace.installed() || !window.valid()) return 11;
  auto renderer = create_vulkan_renderer({.native_surface = window.surface(),
      .framebuffer_size = window.resize_client(damage_width, damage_height),
      .scale = {1}, .transparent_background = false});
  if (!renderer || !*renderer) return 12;
  const auto info = (*renderer)->backend_info();
  if (!validate_pixel_backend_info(RendererBackend::vulkan, info) || info.software_adapter ||
      !info.adapter_luid || !*info.adapter_luid) return 13;
  if (!partial) oracle.adapter = info;
  if (info.adapter_luid != oracle.adapter.adapter_luid || info.vendor_id != oracle.adapter.vendor_id ||
      info.adapter_name != oracle.adapter.adapter_name) return 14;
  std::map<std::uint32_t, Slot> slots;
  unsigned recovered = 0;
  for (unsigned i = 0; i < damage_warmup + damage_frames; ++i) {
    pump_messages();
    trace.begin_frame();
    auto frame = begin_pixel_capture(**renderer);
    if (!frame) return 15;
    paint_damage_workload(**frame, i, mixed);
    if (!(*frame)->present()) return 16;
    const auto pass = trace.completed_pass();
    auto pixels = completed_pixel_capture(**renderer);
    if (!pass || pass->generation != 1 || pass->clipped == partial || !pixels ||
        pass->extent.width != damage_width || pass->extent.height != damage_height ||
        pixels->width != damage_width || pixels->height != damage_height) return 17;
    const auto [offset, size] = pass->area;
    if (offset.x < 0 || offset.y < 0 || !size.width || !size.height ||
        std::uint64_t(offset.x) + size.width > damage_width ||
        std::uint64_t(offset.y) + size.height > damage_height) return 18;
    const auto* snapshot = (*renderer)->last_frame_diagnostic_snapshot();
    if (mixed && (!snapshot || !damage_overlay_ok(*snapshot, i) || !damage_overlay_visible(*pixels, i))) {
      std::fprintf(stderr, "Mixed layer mismatch partial=%d frame=%u image=%u\n", partial, i, pass->image);
      return 23;
    }
    const bool regional = size.width != damage_width || size.height != damage_height;
    if (!partial && regional) return 19;
    if (partial) {
      auto& slot = slots[pass->image];
      const auto step = i % damage_period;
      const auto cycle = slot.sequence.observe(step, mixed ? damage_overlay(i) : 0, regional, i >= damage_warmup);
      if (!cycle || (regional && !changes_inside(pass->area, oracle.period.at(slot.previous),
                                                 oracle.period.at(step)))) return 19;
      if (*cycle) recovered |= 1u << (*cycle - 1);
      if (regional && i >= damage_warmup) ++oracle.regional;
      slot.previous = step;
    }
    // Retain only the first period, but verify *every* full and partial frame.
    if (!partial && i < damage_period) {
      if (i && pixels->rgba8 == oracle.period.back().rgba8) return 20;
      oracle.period.push_back(std::move(*pixels));
    } else {
      const auto& expected = oracle.period.at(i % damage_period);
      if (pixels->encoding != expected.encoding || pixels->rgba8 != expected.rgba8) {
        std::fprintf(stderr, "RGBA mismatch partial=%d frame=%u image=%u\n", partial, i, pass->image);
        return 21;
      }
    }
  }
  return partial && mixed && recovered != 7 ? 24 : 0;
}
} // namespace

int verify_damage_workload(bool mixed) {
  Oracle oracle;
  if (const auto result = replay(oracle, false, mixed)) return result;
  if (const auto result = replay(oracle, true, mixed)) return result;
  if (!oracle.regional) return 22;
  std::printf("damage.verified luid=%llu vendor=%u software=0 width=%u height=%u frames=%u period=%u partial=%u%s\n",
      static_cast<unsigned long long>(*oracle.adapter.adapter_luid), oracle.adapter.vendor_id,
      damage_width, damage_height, damage_warmup + damage_frames, damage_period, oracle.regional,
      mixed ? " mixed=1" : "");
  return 0;
}

} // namespace cgpui_test
