#pragma once

#include "vulkan_frame_geometry_buffer_internal.hpp"
#include "vulkan_image_texture_resources_internal.hpp"

namespace cgpui {

// Shared by G1 and S3. Each producer has a separate render pass, pool,
// attachment cache and lifetime observer, never the UI bitmap identity.
enum class VulkanDepthSource { scene, mesh };

struct VulkanDepthTarget {
  VulkanDepthSource source = VulkanDepthSource::scene;
  VulkanImageTextureResource color, depth;
  VkFramebuffer framebuffer = VK_NULL_HANDLE;
  VulkanFrameGeometryBufferResources vertices, indices;

  bool matches(VkExtent2D extent) const;
  void begin(VkCommandBuffer commands, VkRenderPass pass, VkPipeline pipeline, Color clear) const;
  void release(VkDevice device);
};

struct VulkanDepthPass {
  VulkanDepthSource source = VulkanDepthSource::scene;
  VkRenderPass pass = VK_NULL_HANDLE;
  VkFormat depth_format = VK_FORMAT_UNDEFINED;
  VkPipelineLayout layout = VK_NULL_HANDLE;
  VulkanImageTextureResources descriptors;

  Result<void> create(VkPhysicalDevice physical, VkDevice device, VulkanDepthSource producer);
  Result<void> create_target(VkPhysicalDevice physical, VkDevice device, VkExtent2D extent,
                             VulkanDepthTarget& target) const;
  Result<void> create_depth_pipeline(VkDevice device, std::span<const std::uint32_t> vertex,
      std::span<const std::uint32_t> fragment, const VkVertexInputBindingDescription& binding,
      std::span<const VkVertexInputAttributeDescription> attributes,
      const VkPipelineDepthStencilStateCreateInfo& depth,
      const VkPipelineColorBlendAttachmentState& write, VkPipelineLayout pipeline_layout, VkPipeline& pipeline) const;
  void release(VkDevice device);
};

} // namespace cgpui
