#pragma once

#include "vulkan_image_texture_uploads_internal.hpp"

namespace cgpui {
class ImageFilter;

// The three subresources have disjoint allocations. Only output is eligible
// for the ordinary image pipeline, never source or scratch.
struct VulkanFilterTarget {
  VulkanImageTextureResource source, scratch, output;
  VkFramebuffer horizontal = VK_NULL_HANDLE, vertical = VK_NULL_HANDLE;
  VulkanImageTextureStagingUpload staging;
  std::weak_ptr<const ImageFilter> uploaded;
  std::shared_ptr<const ImageFilter> scheduled;

  Result<void> prepare(VkPhysicalDevice physical, VkDevice device, VkRenderPass pass,
                       const VulkanImageTextureResources& descriptors);
  void release(VkDevice device);
};

struct VulkanFilterFrame {
  VkRenderPass pass = VK_NULL_HANDLE;
  VkPipelineLayout layout = VK_NULL_HANDLE;
  VkPipeline pipeline = VK_NULL_HANDLE;
  VulkanImageTextureResources descriptors;
  std::vector<VulkanFilterTarget> targets;

  // Called after the graphics fence. A failed acquisition or submission
  // must not publish the new source layout, image identity or render count.
  Result<void> prepare(VkPhysicalDevice physical, VkDevice device,
                       std::span<std::shared_ptr<const ImageFilter>> requests);
  const VulkanImageTextureResource* texture(const ImageDraw& draw) const;
  void record(VkCommandBuffer commands) const;
  void commit();
  void release(VkDevice device);

 private:
  Result<void> create_pipeline(VkPhysicalDevice physical, VkDevice device, const ImageFilter& filter);
};
} // namespace cgpui
