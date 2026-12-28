#include "vulkan_producer_internal.hpp"
#include "cgpui/renderer/vulkan_producer.hpp"

namespace cgpui {

Result<std::unique_ptr<Renderer>> create_vulkan_renderer_with_producer(
    const RenderSurfaceDescriptor& descriptor) {
  return vulkan_window_renderer(descriptor, true);
}

bool vulkan_timeline_available(VkInstance instance, VkPhysicalDevice physical) {
  const auto query = reinterpret_cast<PFN_vkGetPhysicalDeviceFeatures2>(
      vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceFeatures2"));
  if (!query) return false;
  VkPhysicalDeviceTimelineSemaphoreFeaturesKHR timeline{
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TIMELINE_SEMAPHORE_FEATURES_KHR};
  VkPhysicalDeviceFeatures2 features{
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &timeline};
  query(physical, &features);
  return timeline.timelineSemaphore == VK_TRUE;
}

Result<void> VulkanProducer::bind(VkDevice device, std::uint32_t graphics) {
  // Re-resolve against each replacement device, never reuse its predecessor's dispatch.
  counter = reinterpret_cast<PFN_vkGetSemaphoreCounterValueKHR>(
      vkGetDeviceProcAddr(device, "vkGetSemaphoreCounterValueKHR"));
  if (!counter) return std::unexpected(vulkan_error(ErrorCode::renderer_initialization_failed,
      "Vulkan producer requires vkGetSemaphoreCounterValueKHR"));
  family = graphics;
  return {};
}

} // namespace cgpui
