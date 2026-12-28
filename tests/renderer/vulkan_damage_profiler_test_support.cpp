#include "vulkan_damage_profile_internal.hpp"

#include <cmath>
#include <cstring>
#include <new>

namespace cgpui_test {
namespace damage_profile {
State* active = nullptr;
namespace {
VKAPI_ATTR VkResult VKAPI_CALL create_device(VkPhysicalDevice physical, const VkDeviceCreateInfo* info,
    const VkAllocationCallbacks* allocator, VkDevice* device) {
  auto& s = *active;
  const auto result = s.real.vkCreateDevice(physical, info, allocator, device);
  if (s.physical || result != VK_SUCCESS) {
    s.valid = false;
    return result;
  }
  s.physical = physical;
  s.device = *device;
  VkPhysicalDeviceIDProperties id{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ID_PROPERTIES};
  VkPhysicalDeviceProperties2 data{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &id};
  s.real.vkGetPhysicalDeviceProperties2(physical, &data);
  const auto type = data.properties.deviceType;
  if (!id.deviceLUIDValid || id.deviceNodeMask != 1 ||
      (type != VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU && type != VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU))
    s.valid = false;
  static_assert(sizeof(s.info.luid) == VK_LUID_SIZE);
  std::memcpy(&s.info.luid, id.deviceLUID, VK_LUID_SIZE);
  s.info.vendor = data.properties.vendorID;
  s.info.device = data.properties.deviceID;
  s.info.driver = data.properties.driverVersion;
  return result;
}

VKAPI_ATTR VkResult VKAPI_CALL create_pool(VkDevice device, const VkCommandPoolCreateInfo* info,
    const VkAllocationCallbacks* allocator, VkCommandPool* pool) {
  auto& s = *active;
  const auto result = s.real.vkCreateCommandPool(device, info, allocator, pool);
  if (result != VK_SUCCESS || device != s.device ||
      !s.queries.initialize(s.physical, device, info->queueFamilyIndex)) s.valid = false;
  s.info.bits = s.queries.valid_bits();
  const double tick = std::round(1000.0 * s.queries.period());
  if (tick >= 1 && tick < 0x1p64) s.info.tick_ps = static_cast<std::uint64_t>(tick);
  else s.valid = false;
  return result;
}

VKAPI_ATTR VkResult VKAPI_CALL create_chain(VkDevice device, const VkSwapchainCreateInfoKHR* info,
    const VkAllocationCallbacks* allocator, VkSwapchainKHR* chain) {
  auto& s = *active;
  const auto result = s.real.vkCreateSwapchainKHR(device, info, allocator, chain);
  if (s.chain || device != s.device || result != VK_SUCCESS ||
      info->imageExtent.width != damage_width || info->imageExtent.height != damage_height ||
      (info->clipped == VK_FALSE) != s.partial) s.valid = false;
  else {
    s.chain = *chain;
    s.info.present_mode = info->presentMode;
  }
  return result;
}

VKAPI_ATTR VkResult VKAPI_CALL idle(VkDevice device) {
  auto& s = *active;
  const auto result = s.real.vkDeviceWaitIdle(device);
  s.idle = device == s.device && result == VK_SUCCESS && !s.current && !s.pending;
  if (!s.idle) s.valid = false;
  return result;
}

VKAPI_ATTR void VKAPI_CALL destroy_device(VkDevice device, const VkAllocationCallbacks* allocator) {
  auto& s = *active;
  if (device == s.device) {
    s.queries.destroy(); // Called after the renderer has retired its command buffers.
    s.retired = s.valid && s.idle;
    s.device = VK_NULL_HANDLE;
    s.valid = false;
  }
  s.real.vkDestroyDevice(device, allocator);
}
} // namespace
} // namespace damage_profile

using namespace damage_profile;

DamageProfiler::DamageProfiler(bool partial) {
  if (active || !cgpui::ensure_vulkan_windows_loader()) return;
  active = new (std::nothrow) State{};
  if (!active) return;
  active->partial = partial;
#define CGPUI_VULKAN_ENTRY(name) active->real.name = cgpui::name;
#include "vulkan_loader_windows_symbols.inc"
#undef CGPUI_VULKAN_ENTRY
  cgpui::vkCreateDevice = create_device;
  cgpui::vkCreateCommandPool = create_pool;
  cgpui::vkCreateSwapchainKHR = create_chain;
  cgpui::vkDeviceWaitIdle = idle;
  cgpui::vkDestroyDevice = destroy_device;
  install_commands();
  install_submission();
  installed_ = true;
}

DamageProfiler::~DamageProfiler() {
  if (!installed_) return;
#define CGPUI_VULKAN_ENTRY(name) cgpui::name = active->real.name;
#include "vulkan_loader_windows_symbols.inc"
#undef CGPUI_VULKAN_ENTRY
  delete active;
  active = nullptr;
}

bool DamageProfiler::ready(const cgpui::RendererBackendInfo& info) const {
  return installed_ && active->valid && active->chain && active->device &&
         active->info.bits >= 36 && active->info.tick_ps && active->info.luid &&
         info.adapter_luid == active->info.luid && info.vendor_id == active->info.vendor;
}

bool DamageProfiler::start(DamageSample& sample) {
  if (!installed_ || !active->valid || active->current) return false;
  ++active->epoch;
  active->current = &sample;
  active->acquired = active->submitted = active->presented = false;
  return true;
}

bool DamageProfiler::finish() {
  if (!installed_ || !active->valid || !active->presented || active->pending != active->current) return false;
  active->current = nullptr;
  return true;
}

bool DamageProfiler::drain() {
  // The last frame has no next pacing wait. Exclude this fence from the timing series.
  return installed_ && active->valid && active->pending && active->fence &&
      active->real.vkWaitForFences(active->device, 1, &active->fence, VK_TRUE, 10000000000ULL) == VK_SUCCESS &&
      retire(*active);
}

DamageDevice DamageProfiler::device() const { return installed_ ? active->info : DamageDevice{}; }

bool DamageProfiler::retired() const { return installed_ && active->retired && !active->device; }

} // namespace cgpui_test
