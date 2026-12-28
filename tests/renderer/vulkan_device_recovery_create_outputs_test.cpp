#include "vulkan_device_recovery_scene_test_support.hpp"
#include "vulkan_failed_create_test_support.hpp"
#include <iostream>

namespace {
using namespace cgpui;
using namespace cgpui_test;

int run(const char* label, bool rebuild, unsigned nth, auto& create, auto& destroy) {
  VulkanRecoveryHooks hooks;
  RendererPixelTestWindow window(L"CGPUIVulkanCreateOutputs", L"Vulkan failed create outputs");
  if (!hooks.installed() || !window.valid()) return 1;
  auto renderer = create_vulkan_renderer({.native_surface = window.surface(),
      .framebuffer_size = window.framebuffer_size(), .scale = {1}});
  if (!renderer) return 2;
  const auto image = recovery_image();
  const auto baseline = recovery_scene_capture(**renderer, &image);
  if (!baseline || !recovery_scene_pixels(*baseline)) return 3;
  const auto generation = (*renderer)->backend_info().device_generation;
  const auto& fault = fail_nth_create(nth, create, destroy);
  if (rebuild) hooks.arm(VulkanLossSite::resize_wait); // Fail only on the replacement device.
  const auto resize = [&] { return (*renderer)->resize(window.framebuffer_size(), {1}); };
  const auto failed = resize();
  if (!fault.injected || failed || failed.error().code != ErrorCode::renderer_initialization_failed ||
      !recovery_same_pixels((*renderer)->last_frame_pixels(), *baseline)) return 4;
  if (rebuild) {
    const auto again = resize();
    const auto o = hooks.observation();
    if (again || again.error().message != failed.error().message || (*renderer)->begin_frame() ||
        !o.reliable || !o.injected || !o.safely_quiesced || o.device_attempts != 2 ||
        o.devices_created != 2 || o.devices_destroyed != 2 || o.live_devices)
      return recovery_fail(5, "failed replacement did not leave a terminal, retired device");
  } else {
    auto blocked = recovery_scene_frame(**renderer, nullptr, false); // No swapchain to capture yet.
    if (!blocked) return 6;
    const auto rejected = (*blocked)->present();
    if (rejected || rejected.error().code != ErrorCode::renderer_initialization_failed) return 6;
    blocked->reset();
    if (!resize()) return 7;
    const auto restored = recovery_scene_capture(**renderer);
    if (!restored || !recovery_same_pixels(&*restored, *baseline) || hooks.observation().device_attempts != 1)
      return recovery_fail(8, "swapchain failure did not recover on the original device");
  }
  if ((*renderer)->backend_info().device_generation != generation) return 9;
  renderer->reset();
  if (fault.invalid_destroy) return recovery_fail(10, "destroyed a failed create output");
  const auto retired = hooks.observation();
  if (!retired.reliable || retired.live_devices || retired.instances_destroyed != 1 || retired.surfaces_destroyed != 1)
    return recovery_fail(11, "failed create leaked the device, surface or instance");
  std::cout << "VULKAN_CREATE_OUTPUT site=" << label << " oom=1 invalid_destroy=0 "
            << (rebuild ? "terminal=1" : "resize_restored=1") << '\n';
  return 0;
}
} // namespace

int main() {
  cgpui_test::VulkanRecoveryDeadline deadline;
  if (!deadline.valid()) return 20;
  int first = 0;
  auto check = [&](const char* label, bool rebuild, unsigned nth, auto& create, auto& destroy) {
    if (const int code = run(label, rebuild, nth, create, destroy)) {
      std::cerr << "Failed create check: " << label << " exit=" << code << '\n';
      if (!first) first = code;
    }
  };
  check("command_pool", true, 1, cgpui::vkCreateCommandPool, cgpui::vkDestroyCommandPool);
  for (unsigned i : {1u, 2u}) {
    check(i == 1 ? "image_layout" : "glyph_layout", true, i,
          cgpui::vkCreateDescriptorSetLayout, cgpui::vkDestroyDescriptorSetLayout);
    check(i == 1 ? "image_pool" : "glyph_pool", true, i,
          cgpui::vkCreateDescriptorPool, cgpui::vkDestroyDescriptorPool);
  }
  check("render_pass", false, 1, cgpui::vkCreateRenderPass, cgpui::vkDestroyRenderPass);
  check("text_pipeline", false, 1, cgpui::vkCreatePipelineLayout, cgpui::vkDestroyPipelineLayout);
  check("image_pipeline", false, 2, cgpui::vkCreatePipelineLayout, cgpui::vkDestroyPipelineLayout);
  check("rounded_pipeline", false, 3, cgpui::vkCreatePipelineLayout, cgpui::vkDestroyPipelineLayout);
  return first;
}
