#include "vulkan_retirement_internal.hpp"

namespace {
std::uintptr_t identity{};
const auto device = reinterpret_cast<VkDevice>(&identity);
VkResult initial{}, retry{};
unsigned calls{};

VKAPI_ATTR VkResult VKAPI_CALL wait_idle(VkDevice requested) {
  if (requested != device) return VK_ERROR_INITIALIZATION_FAILED;
  ++calls;
  return calls == 1 ? initial : calls == 2 ? retry : VK_SUCCESS;
}

bool check(VkResult first, VkResult next, VkResult expected, unsigned attempts) {
  initial = first;
  retry = next;
  calls = 0;
  return cgpui::vulkan_retirement_error(device, wait_idle) == expected && calls == attempts;
}
} // namespace

int main() {
  // No loader or native device. Success here means safe to release only,
  // never that a submission or its readback succeeded.
  if (!check(VK_SUCCESS, VK_ERROR_UNKNOWN, VK_SUCCESS, 1) ||
      !check(VK_ERROR_DEVICE_LOST, VK_ERROR_UNKNOWN, VK_SUCCESS, 1)) return 1;
  for (auto oom : {VK_ERROR_OUT_OF_HOST_MEMORY, VK_ERROR_OUT_OF_DEVICE_MEMORY}) {
    if (!check(oom, VK_SUCCESS, VK_SUCCESS, 2) || !check(oom, VK_ERROR_DEVICE_LOST, VK_SUCCESS, 2)) return 2;
    if (!check(oom, VK_ERROR_OUT_OF_HOST_MEMORY, VK_ERROR_OUT_OF_HOST_MEMORY, 2) ||
        !check(oom, VK_ERROR_OUT_OF_DEVICE_MEMORY, VK_ERROR_OUT_OF_DEVICE_MEMORY, 2) ||
        !check(oom, VK_ERROR_UNKNOWN, VK_ERROR_UNKNOWN, 2)) return 3;
  }
  for (auto other : {VK_ERROR_UNKNOWN, VK_ERROR_VALIDATION_FAILED_EXT, VK_TIMEOUT, VK_NOT_READY})
    if (!check(other, VK_SUCCESS, other, 1)) return 4;
  return 0;
}
