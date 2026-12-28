#pragma once

#include "vulkan_image_texture_resources_internal.hpp"

namespace cgpui {
class ComputePass;
class ComputeProgram;

struct VulkanComputeBuffer {
  VkBuffer buffer = VK_NULL_HANDLE;
  VkDeviceMemory memory = VK_NULL_HANDLE;
  VkDeviceSize bytes = 0;
};

struct VulkanComputePipelines {
  std::weak_ptr<const ComputeProgram> program;
  VkPipeline dispatch = VK_NULL_HANDLE;
  VkPipeline display = VK_NULL_HANDLE;

  Result<void> create(VkDevice device, VkRenderPass pass, VkPipelineLayout layout,
                      const std::shared_ptr<const ComputeProgram>& source);
  void release(VkDevice device);
};

struct VulkanComputeFrame;

struct VulkanComputeTarget {
  VulkanComputeBuffer input, sums;
  VulkanImageTextureResource output;
  VkFramebuffer framebuffer = VK_NULL_HANDLE;
  VkDescriptorSet storage = VK_NULL_HANDLE;
  std::weak_ptr<const ComputePass> uploaded;
  std::shared_ptr<const ComputePass> scheduled;
  // Borrowed per frame; the bounded program cache owns both handles.
  VkPipeline dispatch = VK_NULL_HANDLE, display = VK_NULL_HANDLE;

  bool matches(const ComputePass& job) const;
  Result<void> prepare(VkPhysicalDevice physical, VkDevice device, const VulkanComputeFrame& frame);
  Result<void> bind_storage(VkDevice device, const VulkanComputeFrame& frame);
  void release(VkDevice device, VkDescriptorPool pool);
};

struct VulkanComputeFrame {
  static constexpr VkShaderStageFlags stages = VK_SHADER_STAGE_COMPUTE_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
  VkRenderPass pass = VK_NULL_HANDLE;
  VkPipelineLayout layout = VK_NULL_HANDLE;
  VkDescriptorSetLayout storage_layout = VK_NULL_HANDLE;
  VkDescriptorPool storage_pool = VK_NULL_HANDLE;
  VulkanImageTextureResources descriptors;
  std::vector<VulkanComputeTarget> targets;

  // Shared graphics/compute queue. Preparation runs after its frame fence:
  // the buffers and descriptors are no longer referenced by pending commands.
  Result<void> prepare(VkPhysicalDevice physical, VkDevice device, std::uint32_t graphics_family,
                       std::span<std::shared_ptr<const ComputePass>> requested);
  const VulkanImageTextureResource* texture(const ImageDraw& draw) const;
  void record(VkCommandBuffer commands) const;
  void commit();
  void release(VkDevice device);

 private:
  std::vector<VulkanComputePipelines> pipelines;
  Result<void> create(VkPhysicalDevice physical, VkDevice device, std::uint32_t graphics_family);
  Result<void> create_storage_layout(VkDevice device);
  Result<void> prepare_pipelines(VkDevice device);
};

} // namespace cgpui
