#pragma once
#include "vulkan_device_recovery_hooks_test_support.hpp"
#include <bit>
#include <type_traits>

namespace cgpui_test {

// Used serially inside VulkanRecoveryHooks, which restores the imports.
// All real calls except the selected create go through to the driver.
struct FailedCreateObservation {
  unsigned remaining = 0;
  bool injected = false;
  bool invalid_destroy = false;
};

template<class Info, class Handle>
const FailedCreateObservation& fail_nth_create(
    unsigned nth,
    VkResult (VKAPI_PTR *&create)(VkDevice, const Info*, const VkAllocationCallbacks*, Handle*),
    void (VKAPI_PTR *&destroy)(VkDevice, Handle, const VkAllocationCallbacks*)) {
  static FailedCreateObservation observation;
  static std::remove_reference_t<decltype(create)> real_create;
  static std::remove_reference_t<decltype(destroy)> real_destroy;
  real_create = create;
  real_destroy = destroy;
  observation = {.remaining = nth};
  create = [](VkDevice device, const Info* info, const VkAllocationCallbacks* allocator, Handle* out) {
    if (!observation.remaining || --observation.remaining)
      return real_create(device, info, allocator, out);
    observation.injected = true;
    *out = std::bit_cast<Handle>(UINT64_MAX);
    return VK_ERROR_OUT_OF_HOST_MEMORY;
  };
  destroy = [](VkDevice device, Handle handle, const VkAllocationCallbacks* allocator) {
    if (handle == std::bit_cast<Handle>(UINT64_MAX)) observation.invalid_destroy = true;
    else real_destroy(device, handle, allocator);
  };
  return observation;
}

} // namespace cgpui_test
