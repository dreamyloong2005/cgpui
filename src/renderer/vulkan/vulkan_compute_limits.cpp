#include "vulkan_compute_limits_internal.hpp"
#include "cgpui/renderer/compute_pass.hpp"

namespace cgpui {

bool vulkan_compute_queue_supported(std::span<const VkQueueFamilyProperties> families,
                                     std::uint32_t family) {
  constexpr VkQueueFlags both = VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT;
  return family < families.size() && families[family].queueCount &&
         (families[family].queueFlags & both) == both;
}

bool vulkan_compute_fits(const ComputePass& job, const VkPhysicalDeviceLimits& limits) {
  const auto threads = job.program->group_size();
  return job.width <= limits.maxImageDimension2D && job.height <= limits.maxImageDimension2D &&
         job.width <= limits.maxFramebufferWidth && job.height <= limits.maxFramebufferHeight &&
         job.width <= limits.maxViewportDimensions[0] && job.height <= limits.maxViewportDimensions[1] &&
         job.input.size() * sizeof(std::uint32_t) <= limits.maxStorageBufferRange &&
         job.output_count * sizeof(std::uint32_t) <= limits.maxStorageBufferRange &&
         limits.maxPerStageDescriptorStorageBuffers >= 2 && limits.maxDescriptorSetStorageBuffers >= 3 &&
         limits.maxPushConstantsSize >= 32 && job.groups <= limits.maxComputeWorkGroupCount[0] &&
         threads <= limits.maxComputeWorkGroupSize[0] && threads <= limits.maxComputeWorkGroupInvocations;
}

} // namespace cgpui
