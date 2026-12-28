#include "vulkan_state_internal.hpp"

namespace cgpui {

VulkanRendererState::SurfaceIdle VulkanRendererState::wait_for_surface_idle() const {
  if (!native_.producer.requested) return {vkDeviceWaitIdle(device_), LossSite::idle_wait};
  // WSI recovery and resize retire both sides of the binary semaphore pair,
  // not independent work which may need a future host signal to finish.
  auto result = vkQueueWaitIdle(graphics_queue_);
  if (result == VK_SUCCESS && graphics_queue_ != present_queue_)
    result = vkQueueWaitIdle(present_queue_);
  // Even DEVICE_LOST here does not prove all queues have retired.
  return {result, LossSite::operation};
}

} // namespace cgpui
