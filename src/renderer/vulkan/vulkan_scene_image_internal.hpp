#pragma once

#include "../scene_image_observer_internal.hpp"
#include "vulkan_image_texture_resources_internal.hpp"

namespace cgpui {

void vulkan_scene_image_allocated(detail::SceneImage kind, VkDeviceMemory memory) noexcept;
void vulkan_release_scene_image(VkDevice device, detail::SceneImage kind, VulkanImageTextureResource& image);

} // namespace cgpui
