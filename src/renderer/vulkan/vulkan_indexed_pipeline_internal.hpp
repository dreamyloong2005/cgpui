#pragma once

#include "vulkan_rounded_rect_pipeline_internal.hpp"

namespace cgpui {

// Common framebuffer-size layout, fixed blend state and indexed triangle list.
struct VulkanIndexedPipelineSpec {
  std::span<const std::uint32_t> vertex;
  std::span<const std::uint32_t> fragment;
  VkVertexInputBindingDescription binding;
  std::span<const VkVertexInputAttributeDescription> attributes;
};

Result<void> vulkan_create_indexed_pipeline(
    VkDevice, VkRenderPass, const VulkanIndexedPipelineSpec&, VulkanRoundedRectPipelineResources&);

} // namespace cgpui
