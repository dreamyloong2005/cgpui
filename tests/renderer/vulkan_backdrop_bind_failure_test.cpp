#include "vulkan_backdrop_blur_resources_internal.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <string>
#include <type_traits>
#include <utility>

namespace {
// Windows private imports only. Neither the successful prefix nor the
// deliberately unbound image may reach a Vulkan loader or device.
template<class T>
struct Hook {
  T& slot;
  T original;
  Hook(T& target, T replacement) : slot(target), original(std::exchange(target, replacement)) {}
  ~Hook() { slot = original; }
};

template<class T>
T handle(std::uintptr_t id) {
  if constexpr (std::is_pointer_v<T>) return reinterpret_cast<T>(id);
  else return static_cast<T>(id);
}

using Allocator = const VkAllocationCallbacks*;
struct Pool {
  unsigned created = 0;
  std::array<bool, 3> live{};
  bool invalid = false;

  template<class T>
  VkResult create(T* output) {
    if (created >= live.size()) {
      invalid = true;
      return VK_ERROR_INITIALIZATION_FAILED;
    }
    live[created++] = true;
    *output = handle<T>(created);
    return VK_SUCCESS;
  }

  template<class T>
  void destroy(T object) {
    for (unsigned i = 0; i < created; ++i) {
      if (object == handle<T>(i + 1) && std::exchange(live[i], false)) return;
    }
    invalid = true; // Never created or already destroyed.
  }

  bool released(unsigned count) const {
    return !invalid && created == count && live == std::array<bool, 3>{};
  }
};

struct Trace {
  unsigned fail_at = 0, binds = 0, view_attempts = 0;
  Pool passes, images, memory, views, frames;
  bool invalid = false;
} trace;

template<Pool Trace::*pool, class Info, class T>
VKAPI_ATTR VkResult VKAPI_CALL create(VkDevice, const Info*, Allocator, T* out) {
  return (trace.*pool).create(out);
}
template<Pool Trace::*pool, class T>
VKAPI_ATTR void VKAPI_CALL destroy(VkDevice, T object, Allocator) {
  (trace.*pool).destroy(object);
}
VKAPI_ATTR void VKAPI_CALL requirements(VkDevice, VkImage, VkMemoryRequirements* out) {
  *out = {.size = 4096, .alignment = 256, .memoryTypeBits = 1};
}
VKAPI_ATTR void VKAPI_CALL properties(VkPhysicalDevice, VkPhysicalDeviceMemoryProperties* out) {
  out->memoryTypeCount = 1;
  out->memoryTypes[0].propertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
}
VKAPI_ATTR VkResult VKAPI_CALL bind_image(VkDevice, VkImage image, VkDeviceMemory memory, VkDeviceSize offset) {
  const auto n = ++trace.binds;
  if (image != handle<VkImage>(n) || memory != handle<VkDeviceMemory>(n) || offset) trace.invalid = true;
  return n == trace.fail_at ? VK_ERROR_OUT_OF_DEVICE_MEMORY : VK_SUCCESS;
}
VKAPI_ATTR VkResult VKAPI_CALL view(VkDevice, const VkImageViewCreateInfo* info, Allocator, VkImageView* out) {
  ++trace.view_attempts;
  // Stop the unfixed implementation safely with a *different* error.
  if (trace.binds >= trace.fail_at || info->image != handle<VkImage>(trace.binds))
    return VK_ERROR_INITIALIZATION_FAILED;
  return trace.views.create(out);
}

bool rejects(unsigned target) {
  trace = {.fail_at = target};
  cgpui::VulkanBackdropBlurResources resources;
  const auto device = handle<VkDevice>(1);
  const auto result = cgpui::vulkan_prepare_backdrop_blur_resources(
      handle<VkPhysicalDevice>(1), device, VK_FORMAT_B8G8R8A8_UNORM, {32, 32}, resources);
  if (result || result.error().code != cgpui::ErrorCode::renderer_initialization_failed ||
      !result.error().message.contains("vkBindImageMemory") ||
      !result.error().message.contains("VkResult " + std::to_string(VK_ERROR_OUT_OF_DEVICE_MEMORY)) ||
      trace.invalid || trace.binds != target || trace.view_attempts != target - 1 ||
      resources.ready() || resources.format != VK_FORMAT_UNDEFINED) return false;
  const auto clean = [target] {
    return trace.passes.released(3) && trace.images.released(target) && trace.memory.released(target) &&
           trace.views.released(target - 1) && trace.frames.released(target - 1);
  };
  if (!clean()) return false; // prepare must roll back before returning.
  cgpui::vulkan_destroy_backdrop_blur_resources(device, resources);
  return clean(); // Releasing the reset bundle must not destroy anything twice.
}
} // namespace

int main() {
  Hook passes(cgpui::vkCreateRenderPass, create<&Trace::passes, VkRenderPassCreateInfo, VkRenderPass>);
  Hook images(cgpui::vkCreateImage, create<&Trace::images, VkImageCreateInfo, VkImage>);
  Hook sizes(cgpui::vkGetImageMemoryRequirements, requirements);
  Hook types(cgpui::vkGetPhysicalDeviceMemoryProperties, properties);
  Hook memory(cgpui::vkAllocateMemory, create<&Trace::memory, VkMemoryAllocateInfo, VkDeviceMemory>);
  Hook bind(cgpui::vkBindImageMemory, bind_image);
  Hook views(cgpui::vkCreateImageView, view);
  Hook frames(cgpui::vkCreateFramebuffer, create<&Trace::frames, VkFramebufferCreateInfo, VkFramebuffer>);
  Hook drop_frames(cgpui::vkDestroyFramebuffer, destroy<&Trace::frames, VkFramebuffer>);
  Hook drop_views(cgpui::vkDestroyImageView, destroy<&Trace::views, VkImageView>);
  Hook drop_images(cgpui::vkDestroyImage, destroy<&Trace::images, VkImage>);
  Hook release(cgpui::vkFreeMemory, destroy<&Trace::memory, VkDeviceMemory>);
  Hook drop_passes(cgpui::vkDestroyRenderPass, destroy<&Trace::passes, VkRenderPass>);
  int failures = 0;
  for (unsigned target : {1u, 2u, 3u}) {
    if (rejects(target)) continue;
    std::fprintf(stderr, "backdrop bind failure: target=%u binds=%u view_attempts=%u\n",
                 target, trace.binds, trace.view_attempts);
    ++failures;
  }
  return failures;
}
