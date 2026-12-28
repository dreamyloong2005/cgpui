#include "vulkan_producer_waits_internal.hpp"

#include <bit>

namespace cgpui {

VulkanProducerWaits::VulkanProducerWaits(VkSemaphore available, std::span<const VulkanNativeTarget> targets) {
  handles[0] = available;
  values[0] = 0;
  stages[0] = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
  for (const auto& target : targets) {
    const auto& image = target.external;
    if (!target.scheduled || !image.image || !image.timeline) continue;
    const auto semaphore = std::bit_cast<VkSemaphore>(image.timeline);
    std::uint32_t slot = 1;
    while (slot < count && handles[slot] != semaphore) ++slot;
    if (slot == count) {
      // The native frame plan bounds the total number of scheduled targets.
      handles.at(slot) = semaphore;
      stages[slot] = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
      values[slot] = image.value;
      ++count;
    } else {
      values[slot] = std::max(values[slot], image.value);
    }
  }
}

void VulkanProducerWaits::attach(VkSubmitInfo& submission) {
  submission.waitSemaphoreCount = count;
  submission.pWaitSemaphores = handles.data();
  submission.pWaitDstStageMask = stages.data();
  if (count > 1) {
    // Vulkan counts include the binary acquire and render-finished points.
    points = {.sType = VK_STRUCTURE_TYPE_TIMELINE_SEMAPHORE_SUBMIT_INFO_KHR,
              .waitSemaphoreValueCount = count, .pWaitSemaphoreValues = values.data(),
              .signalSemaphoreValueCount = 1, .pSignalSemaphoreValues = values.data()};
    submission.pNext = &points;
  }
}

} // namespace cgpui
