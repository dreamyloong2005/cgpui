#pragma once
#include "vulkan_platform_internal.hpp"

namespace cgpui {

// Single-output vkCreate* calls only, with an empty destination. On failure
// the driver may overwrite the output; cleanup must never see those bits.
template<class Create, class Info, class Handle>
Result<void> vulkan_create_child(VkDevice device, Create create, const Info& info,
                                 Handle& destination, const char* failure) {
  Handle candidate{};
  const VkResult status = create(device, &info, nullptr, &candidate);
  if (status != VK_SUCCESS) return require_vk_success(status, failure);
  destination = candidate;
  return {};
}

} // namespace cgpui
