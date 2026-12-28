#pragma once

#include "cgpui/renderer/external_image.hpp"

struct VkPhysicalDevice_T;
struct VkDevice_T;
struct VkCommandBuffer_T;

namespace cgpui {

struct VulkanImageRequest {
  VkPhysicalDevice_T* physical;
  VkDevice_T* device;
  std::uint32_t width, height;
  // Borrowed until return; evictable on hide, cleared before device destruction.
  std::shared_ptr<void>* cache = nullptr;
  // Only the opt-in producer renderer reserves index 1 in this graphics
  // family. Otherwise UINT32_MAX. Serialize submits and use timeline, not
  // a CPU flag, for cross-queue visibility.
  std::uint32_t producer_family = UINT32_MAX;
};

// The lease owns a 2D, single-layer/sample/mip RGBA8 UNORM SAMPLED image
// and all producer resources. The provider guarantees accurate metadata,
// graphics-family ownership and SHADER_READ_ONLY_OPTIMAL with fragment-read
// visibility before sampling. produce runs outside any render pass.
struct VulkanExternalImage {
  ExternalImageStatus status = ExternalImageStatus::pending;
  VkDevice_T* device = nullptr;
  std::uint64_t image = 0; // std::bit_cast<std::uint64_t>(vk_image)
  std::uint32_t width = 0, height = 0;
  std::uint32_t format = 0;
  std::shared_ptr<void> lease;
  void (*produce)(VkCommandBuffer_T*, void*) noexcept = nullptr;
  ExternalImageCompletion completed;
  // Instead of completed: bit_cast a leased same-device timeline semaphore.
  // Signal after the last transition, monotonically; reserve 0 and UINT64_MAX.
  std::uint64_t timeline = 0, value = 0;
};

using VulkanImageProvider = VulkanExternalImage (*)(const VulkanImageRequest&, void*) noexcept;
[[nodiscard]] Result<NativePass::Handle> make_vulkan_external_image(
    ExternalImageDescriptor desc, std::shared_ptr<void> state, VulkanImageProvider acquire);

} // namespace cgpui
