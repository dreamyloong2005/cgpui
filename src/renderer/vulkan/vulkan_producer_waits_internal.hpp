#pragma once

#include "vulkan_native_frame_internal.hpp"

namespace cgpui {

// Slot zero stays the WSI binary wait. Extra waits provide GPU memory
// dependencies for completed publications; the CPU poll alone cannot.
class VulkanProducerWaits {
 public:
  VulkanProducerWaits(VkSemaphore available, std::span<const VulkanNativeTarget> targets);
  void attach(VkSubmitInfo& submission);

 private:
  static constexpr auto capacity = 1 + detail::max_frame_native_passes;
  std::array<VkSemaphore, capacity> handles;
  std::array<std::uint64_t, capacity> values;
  std::array<VkPipelineStageFlags, capacity> stages;
  std::uint32_t count = 1;
  VkTimelineSemaphoreSubmitInfoKHR points;
};

} // namespace cgpui
