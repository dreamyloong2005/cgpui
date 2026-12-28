// Test executable only: return pending before touching a real WSI image.
// Success always comes from the device, including the acquire semaphore.
#include "../support/frame_wait_test_support.hpp"
#include "cgpui/platform/platform.hpp"
#include "cgpui/renderer/renderer.hpp"

#include <vulkan/vulkan.h>
#include <cstdlib>
#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
bool timeout_fence = false, blocked = false, fail_replacement = false;
unsigned acquires = 0, successes = 0, replacements = 0;
VkResult inject = VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL vkCreateSwapchainKHR(VkDevice device,
    const VkSwapchainCreateInfoKHR* info, const VkAllocationCallbacks* allocator, VkSwapchainKHR* output) {
  if (fail_replacement && info->oldSwapchain) return VK_ERROR_OUT_OF_HOST_MEMORY;
  const auto create = reinterpret_cast<PFN_vkCreateSwapchainKHR>(
      vkGetDeviceProcAddr(device, "vkCreateSwapchainKHR"));
  const auto status = create(device, info, allocator, output);
  if (info->oldSwapchain && status == VK_SUCCESS) ++replacements;
  return status;
}

VKAPI_ATTR VkResult VKAPI_CALL vkWaitForFences(VkDevice device, uint32_t count,
    const VkFence* fences, VkBool32 all, uint64_t timeout) {
  if (timeout_fence) {
    timeout_fence = false;
    blocked |= timeout != 0;
    return VK_TIMEOUT;
  }
  const auto wait = reinterpret_cast<PFN_vkWaitForFences>(vkGetDeviceProcAddr(device, "vkWaitForFences"));
  return wait(device, count, fences, all, timeout);
}

VKAPI_ATTR VkResult VKAPI_CALL vkAcquireNextImageKHR(VkDevice device, VkSwapchainKHR chain,
    uint64_t timeout, VkSemaphore available, VkFence fence, uint32_t* index) {
  ++acquires;
  blocked |= timeout != 0;
  if (inject != VK_SUCCESS && inject != VK_SUBOPTIMAL_KHR) return inject;
  const auto acquire = reinterpret_cast<PFN_vkAcquireNextImageKHR>(
      vkGetDeviceProcAddr(device, "vkAcquireNextImageKHR"));
  const auto status = acquire(device, chain, timeout, available, fence, index);
  successes += status == VK_SUCCESS || status == VK_SUBOPTIMAL_KHR;
  return status == VK_SUCCESS ? inject : status;
}

int main() {
  using namespace cgpui;
  using cgpui_test::wait_for_test_frame;
  const auto* display = std::getenv("WAYLAND_DISPLAY");
  if (!display || !*display) {
    std::cout << "WAYLAND_DISPLAY is not set; skipping Wayland admission\n";
    return 0;
  }
  auto app = create_platform_application();
  CHECK(app);
  auto window = (*app)->create_window({.title = "Wayland admission", .size = {160, 120}},
      [](const PlatformEvent&) {});
  CHECK(window && std::holds_alternative<WaylandSurfaceHandle>((*window)->native_surface()));
  const auto size = (*window)->state();
  auto renderer = create_vulkan_renderer({.native_surface = (*window)->native_surface(),
      .framebuffer_size = size.framebuffer_size, .scale = size.scale});
  CHECK(renderer);
  auto& r = **renderer;
  timeout_fence = true;
  const auto pending = r.begin_frame();
  CHECK(!pending && pending.error().code == ErrorCode::frame_not_ready && !acquires && !timeout_fence);
  for (auto reason : {VK_NOT_READY, VK_TIMEOUT}) {
    inject = reason;
    const auto unavailable = r.begin_frame();
    CHECK(!unavailable && unavailable.error().code == ErrorCode::frame_not_ready);
  }
  CHECK(!blocked && acquires == 2 && !r.last_frame_diagnostic_snapshot());
  inject = VK_SUBOPTIMAL_KHR;
  auto first = wait_for_test_frame(r);
  CHECK(first && successes == 1 && !replacements);
  const auto concurrent = r.begin_frame();
  CHECK(!concurrent && concurrent.error().code == ErrorCode::invalid_argument);
  const auto calls = acquires;
  first->reset();
  // Even a failed preparation must preserve the semaphore, index and
  // post-present resize obligation without replaying the invalid drawing.
  auto invalid = r.begin_frame();
  CHECK(invalid && acquires == calls);
  (*invalid)->draw_image({.bounds = {{8, 8}, {32, 32}}, .asset = {.id = {12}}});
  const auto rejected = (*invalid)->present();
  CHECK(!rejected && rejected.error().code == ErrorCode::invalid_argument && !replacements);
  auto reused = r.begin_frame();
  CHECK(reused && acquires == calls && (*reused)->present() && acquires == calls);
  CHECK(replacements == 1);
  inject = VK_SUCCESS;
  CHECK(r.last_frame_diagnostic_snapshot() && r.last_frame_diagnostic_snapshot()->timings.total_nanoseconds);
  auto stale = wait_for_test_frame(r);
  CHECK(stale && r.resize(size.framebuffer_size, size.scale));
  auto fresh = wait_for_test_frame(r);
  CHECK(fresh && successes == 3);
  const auto retired = (*stale)->present();
  CHECK(!retired && retired.error().code == ErrorCode::frame_retry_required);
  stale->reset();
  CHECK((*fresh)->present() && successes == 3 && !blocked);
  inject = VK_ERROR_OUT_OF_DATE_KHR;
  const auto expired = wait_for_test_frame(r);
  CHECK(!expired && expired.error().code == ErrorCode::frame_retry_required);
  inject = VK_ERROR_OUT_OF_HOST_MEMORY;
  const auto failed = wait_for_test_frame(r);
  CHECK(!failed && failed.error().code == ErrorCode::frame_acquisition_failed);
  inject = VK_SUCCESS;
  auto restored = wait_for_test_frame(r);
  CHECK(restored && (*restored)->present() && successes == 4 && !blocked);
  // Even failed replacement retires the old chain and the semaphore
  // signalled for its outstanding image. Explicit resize must repair both.
  auto outstanding = wait_for_test_frame(r);
  CHECK(outstanding && successes == 5);
  fail_replacement = true;
  CHECK(!r.resize(size.framebuffer_size, size.scale));
  fail_replacement = false;
  const auto orphan = (*outstanding)->present();
  CHECK(!orphan && orphan.error().code == ErrorCode::frame_retry_required);
  const auto incomplete = r.begin_frame();
  CHECK(!incomplete && incomplete.error().code == ErrorCode::renderer_initialization_failed);
  CHECK(r.resize(size.framebuffer_size, size.scale));
  auto final = wait_for_test_frame(r);
  CHECK(final && (*final)->present() && successes == 6 && !blocked);
  return 0;
}
