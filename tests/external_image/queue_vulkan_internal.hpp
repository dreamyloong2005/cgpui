#pragma once

#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
#include "queue_writer.hpp"
#include <vulkan/vulkan_core.h>

namespace lab::external::vk {

struct Producer final : Writer {
  Producer() = default;
  Producer(const Producer&) = delete;
  Producer& operator=(const Producer&) = delete;
  ~Producer() override;

  bool prepare(const cgpui::VulkanImageRequest&, const cgpui::VulkanExternalImage&) noexcept;
  bool submit() noexcept override;
  bool pending() const noexcept override;
  bool unblock() noexcept override;
  bool finish() noexcept override;

  // The consumer borrows this timeline via its image lease. The host
  // never signals it: only the producer queue can publish the image.
  VkSemaphore timeline{};
  static constexpr std::uint64_t value = 1;

 private:
  VkDevice device{};
  VkQueue queue{};
  VkCommandPool pool{};
  VkCommandBuffer commands{};
  VkFence fence{};
  VkSemaphore gate{};
  std::shared_ptr<void> resources;
  // Only unblock() races submit(); the watchdog holds its own reference.
  std::atomic_flag signalled{};
  bool attempted{}, submitted{}, retired{};

  PFN_vkQueueSubmit enqueue{};
  PFN_vkSignalSemaphoreKHR signal{};
  PFN_vkGetSemaphoreCounterValueKHR counter{};
  PFN_vkGetFenceStatus status{};
  PFN_vkWaitForFences wait{};
  PFN_vkDestroyFence destroy_fence{};
  PFN_vkDestroySemaphore destroy_semaphore{};
  PFN_vkDestroyCommandPool destroy_pool{};
};

} // namespace lab::external::vk
#endif
