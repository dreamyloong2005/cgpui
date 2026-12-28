#pragma once

#include "vulkan_platform_internal.hpp"

namespace cgpui {

// Fixed filters always read a sampled source and write every fragment;
// user display stages read storage and can leave a transparent background.
Result<void> vulkan_create_fullscreen_pass(VkPhysicalDevice physical, VkDevice device,
                                           bool sampled_input, VkRenderPass& pass);
Result<void> vulkan_create_fullscreen_pipeline(VkDevice device, VkRenderPass pass, VkPipelineLayout layout,
                                               std::span<const std::uint32_t> vertex,
                                               std::span<const std::uint32_t> fragment, VkPipeline& pipeline);

} // namespace cgpui
