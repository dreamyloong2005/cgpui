#include "vulkan_device_recovery_scene_test_support.hpp"
#include "cgpui/renderer/native_vulkan.hpp"

namespace {
using namespace cgpui;
using namespace cgpui_test;
enum class Case { normal, transient, submit_loss, resize_loss };

// The serial recovery fixture owns the imports. Drain the real device
// before returning an OOM, never overwrite an actual driver failure.
struct IdleTrace {
  static inline PFN_vkDeviceWaitIdle previous{};
  static inline unsigned calls{}, failures{};
  static VKAPI_ATTR VkResult VKAPI_CALL wait(VkDevice device) {
    ++calls;
    const auto result = previous(device);
    return result == VK_SUCCESS && calls <= failures ? VK_ERROR_OUT_OF_HOST_MEMORY : result;
  }
  explicit IdleTrace(unsigned count) {
    calls = 0;
    failures = count;
    previous = cgpui::vkDeviceWaitIdle;
    cgpui::vkDeviceWaitIdle = wait;
  }
  ~IdleTrace() { cgpui::vkDeviceWaitIdle = previous; }
};

int run(Case mode) {
  VulkanRecoveryHooks hooks;
  RendererPixelTestWindow window(L"CGPUIVulkanIdle", L"Vulkan simulated retirement");
  if (!hooks.installed() || !window.valid()) return 1;
  auto renderer = create_vulkan_renderer({.native_surface = window.surface(),
      .framebuffer_size = window.framebuffer_size(), .scale = {1}});
  if (!renderer) return 2;
  const auto image = recovery_image();
  const auto baseline = recovery_scene_capture(**renderer, &image);
  if (!baseline || !recovery_scene_pixels(*baseline)) return 3;
  const auto before = (*renderer)->backend_info();
  const bool loss = mode == Case::submit_loss;
  IdleTrace idle{loss ? 2u : mode == Case::transient ? 1u : 0u};
  std::weak_ptr<unsigned> pin;
  if (mode == Case::resize_loss) {
    hooks.arm(VulkanLossSite::resize_wait);
    if (!(*renderer)->resize(window.framebuffer_size(), {1}) || idle.calls != 1 ||
        !recovery_native_cycle(before, (*renderer)->backend_info(), hooks.observation())) return 4;
  } else {
    auto frame = recovery_scene_frame(**renderer, nullptr, false);
    if (!frame) return 5;
    auto token = std::make_shared<unsigned>();
    pin = token;
    auto pass = make_vulkan_native_pass({8,8}, token, [](const VulkanNativeContext&, void* payload) noexcept {
      ++*static_cast<unsigned*>(payload);
    });
    if (!pass) return 6;
    (*frame)->draw_image({.bounds = {{4,36},{8,8}},
        .asset = {.id = {17}, .logical_size = {8,8}, .pixel_width = 8, .pixel_height = 8}, .native_pass = *pass});
    if (loss) hooks.arm(VulkanLossSite::submit);
    const auto result = (*frame)->present();
    if (*token != 1) return 7;
    if (loss) {
      const auto o = hooks.observation();
      if (result || recovery_retry(result) || !(*pass)->expired() || idle.calls != 2 ||
          !o.reliable || !o.injected || !o.safely_quiesced ||
          o.device_attempts != 1 || o.devices_destroyed || o.live_devices != 1 || (*renderer)->begin_frame() ||
          (*renderer)->backend_info().device_generation != before.device_generation ||
          !recovery_same_pixels((*renderer)->last_frame_pixels(), *baseline)) return 8;
    } else if (!result || idle.calls) return 9;
  }
  // Only the renderer may still pin the recorded payload. The next wait
  // will succeed, so this test never strands a real device or its window.
  if (mode != Case::resize_loss && pin.expired()) return 10;
  renderer->reset();
  const auto o = hooks.observation();
  const unsigned expected = loss ? 3 : mode == Case::normal ? 1 : 2;
  if (!pin.expired() || idle.calls != expected || !o.reliable || o.live_devices ||
      o.devices_destroyed != o.devices_created || o.instances_destroyed != 1 || o.surfaces_destroyed != 1)
    return recovery_fail(11, "unexpected Vulkan teardown wait, pin or lifetime");
  return 0;
}
} // namespace

int main() {
  cgpui_test::VulkanRecoveryDeadline deadline;
  if (!deadline.valid()) return 20;
  for (auto mode : {Case::normal, Case::transient, Case::submit_loss, Case::resize_loss})
    if (const auto result = run(mode)) return result;
  return 0;
}
