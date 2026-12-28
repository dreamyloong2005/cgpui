#include "vulkan_scene_frame_internal.hpp"
#include "vulkan_scene_image_internal.hpp"

#include "../scene_submission_internal.hpp"
#include "vulkan_device_internal.hpp"
#include "vulkan_image_texture_descriptors_internal.hpp"
#include "vulkan_upload_barrier_batch_internal.hpp"

#include <cstring>

namespace cgpui {
namespace {

// Copy tightly packed RGBA directly into a transfer buffer. No intermediate
// CPU bitmap or retained upload entry is needed: the snapshot owns the bytes.
Result<void> stage(VkPhysicalDevice physical, VkDevice device, VulkanSceneAtlas& atlas,
                   const SceneTexture& texture) {
  const VkBufferCreateInfo info{.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
      .size = texture.rgba.size(), .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
      .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
  VkBuffer staging = VK_NULL_HANDLE;
  if (auto ok = require_vk_success(vkCreateBuffer(device, &info, nullptr, &staging),
          "vkCreateBuffer for scene atlas failed"); !ok) return ok;
  atlas.staging = staging;
  VkMemoryRequirements requirements{};
  vkGetBufferMemoryRequirements(device, staging, &requirements);
  auto type = vulkan_find_memory_type(physical, requirements.memoryTypeBits,
      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
  if (!type) return std::unexpected(type.error());
  const VkMemoryAllocateInfo allocation{.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
      .allocationSize = requirements.size, .memoryTypeIndex = *type};
  VkDeviceMemory memory = VK_NULL_HANDLE;
  if (auto ok = require_vk_success(vkAllocateMemory(device, &allocation, nullptr, &memory),
          "vkAllocateMemory for scene atlas failed"); !ok) return ok;
  atlas.memory = memory;
  if (auto ok = require_vk_success(vkBindBufferMemory(device, staging, memory, 0),
          "vkBindBufferMemory for scene atlas failed"); !ok) return ok;
  void* mapped = nullptr;
  if (auto ok = require_vk_success(vkMapMemory(device, memory, 0, info.size, 0, &mapped),
          "vkMapMemory for scene atlas failed"); !ok) return ok;
  std::memcpy(mapped, texture.rgba.data(), texture.rgba.size());
  vkUnmapMemory(device, memory);
  return {};
}

void transition(VkCommandBuffer commands, VkImage image, VkImageLayout from, VkImageLayout to) {
  const auto barrier = vulkan_upload_image_barrier(image, from, to);
  vkCmdPipelineBarrier(commands, vulkan_upload_layout_stage(from), vulkan_upload_layout_stage(to),
                       0, 0, nullptr, 0, nullptr, 1, &barrier);
}

} // namespace

Result<void> VulkanSceneAtlas::prepare(VkPhysicalDevice physical, VkDevice device,
    const VulkanImageTextureResources& descriptors, const ScenePass& scene) {
  if (committed.lock() == scene.atlas) return {};
  const auto& texture = *scene.atlas;
  if (image.extent.width != texture.width || image.extent.height != texture.height) {
    release(device);
    // The allocator requires a nonzero descriptor id. This descriptor is
    // private to the slot; it never participates in asset lookup or eviction.
    const ImageAssetDescriptor descriptor{.id = {1}, .pixel_width = texture.width,
        .pixel_height = texture.height, .stride = texture.width * 4,
        .format = ImageFormat::rgba8_unorm, .byte_size = texture.rgba.size()};
    auto created = vulkan_create_image_texture_resource(physical, device, descriptor);
    if (!created) return std::unexpected(created.error());
    image = *created;
    vulkan_scene_image_allocated(detail::SceneImage::atlas, image.memory);
    if (auto ok = vulkan_bind_image_texture_resource_descriptors(device, descriptors, image); !ok)
      return ok;
  }
  // If this frame is abandoned before submission, both the existing layout
  // and the previous same-size image identity are still valid.
  return stage(physical, device, *this, texture);
}

void VulkanSceneAtlas::record(VkCommandBuffer commands) const {
  if (!staging) return;
  transition(commands, image.image, image.layout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
  const VkBufferImageCopy copy{.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
      .imageExtent = {image.extent.width, image.extent.height, 1}};
  vkCmdCopyBufferToImage(commands, staging, image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
  transition(commands, image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
             VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}

void VulkanSceneAtlas::commit(const ScenePass& scene) {
  if (!staging) return;
  image.layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
  committed = scene.atlas;
  detail::SceneSubmission::record_texture_upload(scene);
}

void VulkanSceneAtlas::retire_staging(VkDevice device) {
  if (staging) vkDestroyBuffer(device, staging, nullptr);
  if (memory) vkFreeMemory(device, memory, nullptr);
  staging = VK_NULL_HANDLE;
  memory = VK_NULL_HANDLE;
}

void VulkanSceneAtlas::release(VkDevice device) {
  retire_staging(device);
  vulkan_release_scene_image(device, detail::SceneImage::atlas, image);
  committed.reset();
}

} // namespace cgpui
