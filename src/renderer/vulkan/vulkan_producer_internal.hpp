#pragma once

#include "vulkan_platform_internal.hpp"

namespace cgpui {

Result<std::unique_ptr<Renderer>> vulkan_window_renderer(const RenderSurfaceDescriptor& descriptor,
                                                        bool producer);
bool vulkan_timeline_available(VkInstance instance, VkPhysicalDevice physical);

struct VulkanProducer {
  bool requested = false;
  std::uint32_t family = UINT32_MAX;
  PFN_vkGetSemaphoreCounterValueKHR counter = nullptr;
  Result<void> bind(VkDevice device, std::uint32_t graphics);
};

} // namespace cgpui
