#include "vulkan_internal.hpp"
#include "vulkan_device_preference_internal.hpp"
#include "vulkan_device_selection_internal.hpp"

#include <optional>

namespace cgpui {

Result<VulkanQueueFamilySearch> VulkanRendererState::find_queue_families(
    VkPhysicalDevice device) const {
  std::uint32_t queue_family_count = 0;
  vkGetPhysicalDeviceQueueFamilyProperties(
      device, &queue_family_count, nullptr);
  if (queue_family_count == 0) {
    return VulkanQueueFamilySearch{};
  }

  std::vector<VkQueueFamilyProperties> queue_families(queue_family_count);
  vkGetPhysicalDeviceQueueFamilyProperties(
      device, &queue_family_count, queue_families.data());

  VulkanQueueFamilies selected;
  for (std::uint32_t index = 0; index < queue_family_count; ++index) {
    const VkQueueFamilyProperties& properties = queue_families[index];
    if (!selected.has_graphics && properties.queueCount >= (native_.producer.requested ? 2u : 1u) &&
        (properties.queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0) {
      selected.graphics = index;
      selected.has_graphics = true;
    }

    VkBool32 present_supported = VK_FALSE;
    if (auto result = require_vk_success(
            vkGetPhysicalDeviceSurfaceSupportKHR(
                device, index, surface_, &present_supported),
            "vkGetPhysicalDeviceSurfaceSupportKHR failed");
        !result) {
      return std::unexpected(result.error());
    }

    if (!selected.has_present && properties.queueCount > 0 &&
        present_supported == VK_TRUE) {
      selected.present = index;
      selected.has_present = true;
    }

    if (selected.has_graphics && selected.has_present) {
      return VulkanQueueFamilySearch{
          .families = selected,
          .suitable = true,
      };
    }
  }

  return VulkanQueueFamilySearch{.families = selected, .suitable = false};
}

Result<bool> VulkanRendererState::has_device_extension(
    VkPhysicalDevice device,
    const char* extension_name) const {
  std::uint32_t extension_count = 0;
  if (auto result = require_vk_success(
          vkEnumerateDeviceExtensionProperties(
              device, nullptr, &extension_count, nullptr),
          "vkEnumerateDeviceExtensionProperties failed");
      !result) {
    return std::unexpected(result.error());
  }

  std::vector<VkExtensionProperties> extensions(extension_count);
  if (auto result = require_vk_success(
          vkEnumerateDeviceExtensionProperties(
              device, nullptr, &extension_count, extensions.data()),
          "vkEnumerateDeviceExtensionProperties failed");
      !result) {
    return std::unexpected(result.error());
  }

  for (const auto& extension : extensions) {
    if (std::strcmp(extension.extensionName, extension_name) == 0) {
      return true;
    }
  }

  return false;
}

Result<void> VulkanRendererState::select_physical_device(VkPhysicalDevice preferred) {
  if (composition_surface()) return select_composition_device(preferred);
  std::uint32_t device_count = 0;
  if (auto result = require_vk_success(
          vkEnumeratePhysicalDevices(instance_, &device_count, nullptr),
          "vkEnumeratePhysicalDevices failed");
      !result) {
    return result;
  }
  if (device_count == 0) {
    return std::unexpected(vulkan_error(
        ErrorCode::renderer_initialization_failed,
        "No Vulkan physical devices found"));
  }

  std::vector<VkPhysicalDevice> devices(device_count);
  if (auto result = require_vk_success(
          vkEnumeratePhysicalDevices(instance_, &device_count, devices.data()),
          "vkEnumeratePhysicalDevices failed");
      !result) {
    return result;
  }
  devices.resize(device_count);
  if (auto selected = vulkan_filter_device_candidates(devices, requested_device_index_, preferred); !selected)
    return selected;

  // Enumeration order wins, except that a transparent surface prefers the
  // first suitable device whose surface can composite premultiplied alpha.
  // Devices below Vulkan 1.1 cannot run the SPIR-V 1.3 shaders.
  std::optional<VulkanDeviceCandidate> selected;
  for (VkPhysicalDevice device : devices) {
    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(device, &properties);
    if (properties.apiVersion < VK_API_VERSION_1_1) {
      continue;
    }
    auto queue_families = find_queue_families(device);
    if (!queue_families) {
      return std::unexpected(queue_families.error());
    }
    if (!queue_families->suitable) {
      continue;
    }

    auto supports_swapchain =
        has_device_extension(device, VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    if (!supports_swapchain) {
      return std::unexpected(supports_swapchain.error());
    }
    if (!*supports_swapchain) {
      continue;
    }
    if (native_.producer.requested) {
      auto available = has_device_extension(device, VK_KHR_TIMELINE_SEMAPHORE_EXTENSION_NAME);
      if (!available) return std::unexpected(available.error());
      if (!*available || !vulkan_timeline_available(instance_, device)) continue;
    }

    const VulkanDeviceCandidate candidate{
        .device = device,
        .families = queue_families->families,
        .composite_alpha = vulkan_surface_composite_alpha(device, surface_),
    };
    if (device == preferred) {
      selected = candidate; // A still-suitable original adapter wins recovery.
      break;
    }
    if (!selected || vulkan_prefer_device_candidate(
                         candidate, *selected,
                         descriptor_.transparent_background)) {
      selected = candidate;
    }
  }

  if (!selected) {
    if (native_.producer.requested)
      return std::unexpected(vulkan_error(ErrorCode::renderer_initialization_failed,
          "Vulkan producer requires two same-family graphics queues, presentation and VK_KHR_timeline_semaphore"));
    return std::unexpected(vulkan_error(
        ErrorCode::renderer_initialization_failed,
        "No Vulkan 1.1 physical device supports graphics, present, and "
        "swapchain"));
  }
  physical_device_ = selected->device;
  graphics_queue_family_ = selected->families.graphics;
  present_queue_family_ = selected->families.present;
  return {};
}

} // namespace cgpui
