#include "queue_probe.hpp"
#include "../support/frame_wait_test_support.hpp"
#include "../support/native_probe_surface.hpp"
#include "vulkan_loader_windows_internal.hpp"

#include <bit>
#include <iostream>
#include <string_view>
#include <utility>

namespace lab::external {
namespace {
using namespace cgpui;
PFN_vkGetDeviceProcAddr resolve{};
PFN_vkAcquireNextImageKHR acquire{};
bool lose{}, timeout{}, injected{};
unsigned bindings{};

VKAPI_ATTR VkResult VKAPI_CALL poll_counter(VkDevice device, VkSemaphore semaphore, std::uint64_t* value) {
  const auto query = std::bit_cast<PFN_vkGetSemaphoreCounterValueKHR>(
      resolve(device, "vkGetSemaphoreCounterValueKHR"));
  const auto result = query(device, semaphore, value);
  if (result != VK_SUCCESS || !std::exchange(lose, false)) return result;
  // Only simulate loss after all work on this healthy device has retired.
  const auto idle = cgpui::vkDeviceWaitIdle(device);
  if (idle != VK_SUCCESS) return idle;
  injected = true;
  return VK_ERROR_DEVICE_LOST;
}

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL lookup(VkDevice device, const char* name) {
  const auto entry = resolve(device, name);
  if (!entry || std::string_view(name) != "vkGetSemaphoreCounterValueKHR") return entry;
  ++bindings;
  return std::bit_cast<PFN_vkVoidFunction>(&poll_counter);
}

VKAPI_ATTR VkResult VKAPI_CALL take(VkDevice device, VkSwapchainKHR chain, std::uint64_t duration,
                                    VkSemaphore semaphore, VkFence fence, std::uint32_t* index) {
  // An unsuccessful acquire has no side effects. Do not drain the producer
  // queue here: the test must observe failure recovery while it is gated.
  if (!std::exchange(timeout, false)) return acquire(device, chain, duration, semaphore, fence, index);
  injected = true;
  return VK_TIMEOUT;
}

bool fail_frame(Scenario& scene, const NativePass::Handle& pass, ErrorCode expected) {
  auto frame = cgpui_test::wait_for_test_frame(scene.renderer, {std::this_thread::get_id()});
  if (!frame) return false;
  (*frame)->clear({0,0,0,1});
  (*frame)->draw_image({.bounds = {{8,8},{32,24}},
      .asset = {.id = {77}, .logical_size = {32,24}, .pixel_width = 32, .pixel_height = 24},
      .native_pass = pass});
  injected = false;
  lose = expected == ErrorCode::frame_retry_required;
  timeout = !lose;
  const auto result = (*frame)->present();
  return injected && !result && result.error().code == expected;
}
} // namespace

QueueVulkanHooks::QueueVulkanHooks() {
  if (!ensure_vulkan_windows_loader()) return;
  resolve = std::exchange(cgpui::vkGetDeviceProcAddr, lookup);
  acquire = std::exchange(cgpui::vkAcquireNextImageKHR, take);
  installed = true;
}
QueueVulkanHooks::~QueueVulkanHooks() {
  if (!installed) return;
  cgpui::vkGetDeviceProcAddr = resolve;
  cgpui::vkAcquireNextImageKHR = acquire;
}

bool queue_vulkan_timeout(Scenario& scene, const NativePass::Handle& pass) {
  const auto before = scene.renderer.backend_info();
  if (!fail_frame(scene, pass, ErrorCode::frame_acquisition_failed) || pass->expired() ||
      before.device_generation != scene.renderer.backend_info().device_generation) return false;
  std::cout << "external.queue simulated_acquire_timeout=1\n";
  return true;
}

bool queue_vulkan_loss(Scenario& scene, const NativePass::Handle& pass) {
  const auto before = scene.renderer.backend_info();
  if (bindings != 1 || !fail_frame(scene, pass, ErrorCode::frame_retry_required)) return false;
  const auto after = scene.renderer.backend_info();
  if (!pass->expired() || bindings != 2 || !native_probe::same_device(before, after) ||
      before.device_generation != 1 || after.device_generation != 2 || !scene.reject(pass, "expired")) return false;
  std::cout << "external.queue simulated_counter_loss=1 generation=1->2 bindings=2\n";
  return true;
}

} // namespace lab::external
