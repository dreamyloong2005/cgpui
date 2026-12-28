#include "queue_vulkan_internal.hpp"

#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <utility>

namespace lab::external {
namespace vk {
namespace {
[[noreturn]] void unsafe_retirement() noexcept {
  // Standalone probe only: never free GPU-visible storage on an
  // unconfirmed fence or return a blocked queue to renderer shutdown.
  std::fputs("External Vulkan probe could not retire the producer queue\n", stderr);
  std::fflush(stderr);
  std::_Exit(91);
}
} // namespace

bool Producer::submit() noexcept {
  if (std::exchange(attempted, true)) return false;
  const VkTimelineSemaphoreSubmitInfoKHR values{
      .sType = VK_STRUCTURE_TYPE_TIMELINE_SEMAPHORE_SUBMIT_INFO_KHR,
      .waitSemaphoreValueCount = 1, .pWaitSemaphoreValues = &value,
      .signalSemaphoreValueCount = 1, .pSignalSemaphoreValues = &value};
  constexpr VkPipelineStageFlags stages = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
  const VkSubmitInfo batch{
      .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .pNext = &values,
      .waitSemaphoreCount = 1, .pWaitSemaphores = &gate, .pWaitDstStageMask = &stages,
      .commandBufferCount = 1, .pCommandBuffers = &commands,
      .signalSemaphoreCount = 1, .pSignalSemaphores = &timeline};
  const auto result = enqueue(queue, 1, &batch, fence);
  // A submit OOM leaves all referenced resources unchanged. A lost
  // device can still have a pending batch; drain it before cleanup.
  if (result == VK_ERROR_OUT_OF_HOST_MEMORY || result == VK_ERROR_OUT_OF_DEVICE_MEMORY) return false;
  submitted = true;
  if (result != VK_SUCCESS) {
    (void)unblock();
    if (!finish() && !retired) unsafe_retirement();
    return false;
  }
  return true;
}

bool Producer::pending() const noexcept {
  std::uint64_t observed{};
  return submitted && !retired && status(device, fence) == VK_NOT_READY &&
         counter(device, timeline, &observed) == VK_SUCCESS && observed < value &&
         !signalled.test(); // A watchdog release cannot count as a closed gate.
}

bool Producer::unblock() noexcept {
  // May run before or during enqueue(). Never take a lock held by submit.
  if (signalled.test_and_set()) return false;
  const VkSemaphoreSignalInfoKHR info{
      .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SIGNAL_INFO_KHR, .semaphore = gate, .value = value};
  const auto result = signal(device, &info);
  if (result != VK_SUCCESS && result != VK_ERROR_DEVICE_LOST) unsafe_retirement();
  return result == VK_SUCCESS;
}

bool Producer::finish() noexcept {
  if (!submitted) return false;
  constexpr std::uint64_t timeout_ns = 5'000'000'000;
  const auto result = wait(device, 1, &fence, VK_TRUE, timeout_ns);
  retired = result == VK_SUCCESS || result == VK_ERROR_DEVICE_LOST;
  std::uint64_t observed{};
  return result == VK_SUCCESS && counter(device, timeline, &observed) == VK_SUCCESS && observed == value;
}

Producer::~Producer() {
  if (submitted && !retired) {
    (void)unblock();
    if (!finish() && !retired) unsafe_retirement();
  }
  if (pool) destroy_pool(device, pool, nullptr);
  if (fence) destroy_fence(device, fence, nullptr);
  if (gate) destroy_semaphore(device, gate, nullptr);
  if (timeline) destroy_semaphore(device, timeline, nullptr);
  // resources then drops the texture and staging buffer.
}
} // namespace vk

std::shared_ptr<Writer> queue_vulkan(const cgpui::VulkanImageRequest& request, Source& source,
                                    cgpui::VulkanExternalImage& output) noexcept {
  if (request.producer_family == UINT32_MAX || !request.device || !request.physical) return {};
  try {
    auto producer = std::make_shared<vk::Producer>();
    auto image = acquire_vulkan(request, &source);
    if (!producer->prepare(request, image)) return {};
    image.status = cgpui::ExternalImageStatus::ready;
    image.produce = nullptr;
    image.timeline = std::bit_cast<std::uint64_t>(producer->timeline);
    image.value = vk::Producer::value;
    // One lifetime across both queues. The writer retains only the original
    // lease, never the published image or its cache entry.
    image.lease = producer;
    output = std::move(image);
    return producer;
  } catch (...) {
    return {};
  }
}

} // namespace lab::external
#endif
