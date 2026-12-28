#include "vulkan_damage_pixel_test_support.hpp"
#include "vulkan_device_recovery_scene_test_support.hpp"

#include <cstdio>
#include <cstdlib>

namespace {
using namespace cgpui;
using namespace cgpui_test;

bool select_experiment(bool enabled) {
  // Private to this standalone test process. Exercise the unset default.
  return _putenv_s("CGPUI_VULKAN_PARTIAL_REDRAW", enabled ? "1" : "") == 0;
}

bool same_adapter(const RendererBackendInfo& a, const RendererBackendInfo& b) {
  return a.backend == b.backend && a.vendor_id == b.vendor_id && a.adapter_luid == b.adapter_luid &&
         a.adapter_name == b.adapter_name && a.software_adapter == b.software_adapter;
}

bool simulate_loss(Renderer& renderer, VulkanRecoveryHooks& hooks, DamageTrace& trace) {
  const auto before = renderer.backend_info();
  const auto baseline = completed_pixel_capture(renderer);
  trace.begin_frame();
  auto frame = begin_pixel_capture(renderer);
  if (!baseline || !frame) return false;
  paint_damage_scene(**frame, 0);
  hooks.arm(VulkanLossSite::submit);
  if (!recovery_retry((*frame)->present()) || trace.completed_pass()) return false;
  const auto* retained = renderer.last_frame_pixels();
  return (!retained || recovery_same_pixels(retained, *baseline)) &&
         recovery_native_cycle(before, renderer.backend_info(), hooks.observation());
}

int replay(bool enabled, std::vector<RendererFramePixels>& reference, RendererBackendInfo& adapter) {
  if (!select_experiment(enabled)) return 1;
  VulkanRecoveryHooks hooks;
  DamageTrace trace;
  RendererPixelTestWindow window(L"CGPUIVulkanDamagePixels", L"Vulkan redraw replay");
  if (!hooks.installed() || !trace.installed() || !window.valid()) return 2;
  auto created = create_vulkan_renderer({.native_surface = window.surface(),
      .framebuffer_size = window.framebuffer_size(), .scale = {1}, .transparent_background = false});
  if (!created || !*created) return 3;
  auto& renderer = **created;
  const auto initial = renderer.backend_info();
  if (!validate_pixel_backend_info(RendererBackend::vulkan, initial)) return 4;
  if (!enabled) adapter = initial;
  if (!same_adapter(initial, adapter) || initial.device_generation != adapter.device_generation) return 5;
  for (unsigned stage = 0; stage < 3; ++stage) {
    if (!select_experiment(enabled)) return 6;
    if (stage == 1 && !renderer.resize(window.resize_client(96, 80), {1})) return 7;
    if (stage == 2 && !simulate_loss(renderer, hooks, trace)) return 8;
    // Changing the environment mid-chain must not change the admitted mode.
    if (!select_experiment(!enabled)) return 9;
    DamageStage observations;
    for (unsigned step = 0; step < damage_stage_frames; ++step) {
      trace.begin_frame();
      auto frame = begin_pixel_capture(renderer);
      if (!frame) return 10;
      paint_damage_scene(**frame, step);
      if (!pixel_test_ok((*frame)->present(), "damage replay present")) return 11;
      const auto pass = trace.completed_pass();
      auto pixels = completed_pixel_capture(renderer);
      const auto current = renderer.backend_info();
      if (!pass || !pixels || !same_adapter(current, initial) ||
          current.device_generation != initial.device_generation + (stage == 2) ||
          !observations.check(stage, step, enabled, *pass, std::move(*pixels), reference)) {
        std::fprintf(stderr, "damage comparison failed: enabled=%d stage=%u step=%u\n", enabled, stage, step);
        return 12;
      }
    }
    if (!observations.finish(stage, enabled)) return 13;
    if (enabled && stage == 2 && !observations.uncaptured(renderer, trace, stage, reference)) return 16;
  }
  return 0;
}
} // namespace

int main() {
  VulkanRecoveryDeadline deadline;
  if (!deadline.valid()) return 14;
  std::vector<RendererFramePixels> reference;
  RendererBackendInfo adapter;
  if (const int result = replay(false, reference, adapter)) return result;
  if (reference.size() != 3 * damage_stage_frames) return 15;
  if (const int result = replay(true, reference, adapter)) return 20 + result;
  std::printf("VULKAN_DAMAGE_MATCH frames=%zu adapter=%s software=%d simulated_loss=1\n",
              reference.size(), adapter.adapter_name.c_str(), adapter.software_adapter);
  return std::fflush(stdout) || std::ferror(stdout);
}
