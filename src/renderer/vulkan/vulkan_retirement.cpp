#include "vulkan_retirement_internal.hpp"

namespace cgpui {

VkResult vulkan_retirement_error(VkDevice device, PFN_vkDeviceWaitIdle wait) noexcept {
  auto result = wait(device);
  // One retry for transient memory pressure. Do not spin, and do not
  // substitute a submit fence (it may be reset or omit the present queue).
  if (result == VK_ERROR_OUT_OF_HOST_MEMORY || result == VK_ERROR_OUT_OF_DEVICE_MEMORY)
    result = wait(device);
  // Vulkan "Lost Device": for resource-in-use checks, DEVICE_LOST has
  // the effect of SUCCESS for the operation that returned it. Here that
  // operation is an all-queues wait, not a submission.
  return result == VK_ERROR_DEVICE_LOST ? VK_SUCCESS : result;
}

} // namespace cgpui
