#pragma once

#include "provider.hpp"

#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
#include <vulkan/vulkan_core.h>

namespace lab::external::vk {

struct Lease {
  std::shared_ptr<Counts> counts;
  VkDevice device{};
  VkImage texture{};
  VkBuffer staging{};
  VkDeviceMemory texture_memory{}, staging_memory{};
  VkExtent3D extent{};
  VkFormat format{};
  PFN_vkDestroyImage destroy_image{};
  PFN_vkDestroyBuffer destroy_buffer{};
  PFN_vkFreeMemory free_memory{};
  PFN_vkCmdPipelineBarrier barrier{};
  PFN_vkCmdCopyBufferToImage copy{};

  Lease() = default;
  Lease(const Lease&) = delete;
  Lease& operator=(const Lease&) = delete;
  ~Lease();
};

bool upload(const cgpui::VulkanImageRequest& request, const Frame& frame, Fault fault, Lease& lease) noexcept;

} // namespace lab::external::vk
#endif
