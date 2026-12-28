#pragma once

#include "vulkan_image_texture_resources_internal.hpp"
#include "vulkan_producer_internal.hpp"
#include "../external_submission_internal.hpp"
#include "../native_submission_internal.hpp"

namespace cgpui {

struct VulkanNativeTarget {
  VulkanImageTextureResource output;
  VkFramebuffer framebuffer = VK_NULL_HANDLE;
  NativePass::Handle scheduled;
  NativePass::Handle in_flight;
  VulkanExternalImage external{};

  Result<void> create(VkPhysicalDevice physical, VkDevice device, VkRenderPass pass,
                      const VulkanImageTextureResources& descriptors);
  Result<void> import_view(VkDevice device, const VulkanImageTextureResources& descriptors);
  void discard_unsubmitted();
  void release(VkDevice device);
};

Result<void> vulkan_acquire_external_images(VkPhysicalDevice physical, VkDevice device,
    std::span<const NativePass::Handle> requests, std::span<VulkanExternalImage> images,
    const VulkanProducer& producer, VkResult& failure);

struct VulkanNativeFrame {
  VulkanProducer producer;
  std::vector<VulkanNativeTarget> targets;
  VkRenderPass pass = VK_NULL_HANDLE;

  Result<void> prepare(VkPhysicalDevice physical, VkDevice device, std::span<const NativePass::Handle> requests,
                       VkResult& failure);
  const VulkanImageTextureResource* texture(const ImageDraw& draw) const;
  void record(VkCommandBuffer commands) const;
  void pin_in_flight() noexcept;
  void commit() noexcept;
  void revoke_device() noexcept;
  void discard_cache_update() noexcept;
  void release(VkDevice device);
  void close() noexcept;

 private:
  // This identity survives attachment eviction and swapchain changes, but
  // never a device replacement or closure of the renderer that lent it.
  std::shared_ptr<detail::NativeDevice> owner;
  bool closed = false;
  VkDevice borrowed = VK_NULL_HANDLE;
  VulkanImageTextureResources descriptors;

  void retire_targets(VkDevice device);
};

} // namespace cgpui
