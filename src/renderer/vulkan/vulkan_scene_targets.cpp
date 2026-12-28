#include "vulkan_scene_frame_internal.hpp"
#include "vulkan_scene_image_internal.hpp"

#include <bit>

namespace cgpui {

void vulkan_scene_image_allocated(detail::SceneImage kind, VkDeviceMemory memory) noexcept {
  if (auto* observer = detail::SceneImageObserver::current)
    observer->vulkan_memory(kind, std::bit_cast<std::uint64_t>(memory), true);
}

void vulkan_release_scene_image(VkDevice device, detail::SceneImage kind, VulkanImageTextureResource& image) {
  const auto key = std::bit_cast<std::uint64_t>(image.memory);
  vulkan_destroy_image_texture_resource(device, image);
  if (auto* observer = detail::SceneImageObserver::current; observer && device && key)
    observer->vulkan_memory(kind, key, false);
}

void VulkanSceneTarget::release(VkDevice device) {
  VulkanDepthTarget::release(device);
  atlas.release(device);
  scheduled.reset();
  committed.reset();
}

} // namespace cgpui
