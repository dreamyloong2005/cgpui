#include "vulkan_depth_pass_internal.hpp"
#include "vulkan_scene_image_internal.hpp"
#include "vulkan_device_internal.hpp"
#include "vulkan_image_texture_descriptors_internal.hpp"
#include "../mesh_image_observer_internal.hpp"

#include <bit>

namespace cgpui {
namespace {
void mesh_image(bool depth, VkDeviceMemory memory, bool allocated) {
  if (auto* observer = detail::MeshImageObserver::current; observer && memory)
    observer->vulkan_memory(depth ? detail::MeshImage::depth : detail::MeshImage::color,
                            std::bit_cast<std::uint64_t>(memory), allocated);
}

Result<void> attachment(VkPhysicalDevice physical, VkDevice device, VkExtent2D extent,
                        VkFormat format, VulkanDepthSource source, bool depth, VulkanImageTextureResource& resource) {
  resource.extent = extent;
  resource.format = format;
  const VkImageUsageFlags usage = depth ? VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT :
      (VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT);
  const VkImageCreateInfo image{.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
      .imageType = VK_IMAGE_TYPE_2D, .format = format, .extent = {extent.width, extent.height, 1},
      .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT,
      .tiling = VK_IMAGE_TILING_OPTIMAL, .usage = usage, .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
      .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
  if (auto ok = require_vk_success(vkCreateImage(device, &image, nullptr, &resource.image),
          "vkCreateImage for offscreen attachment failed"); !ok) return ok;
  VkMemoryRequirements requirements{};
  vkGetImageMemoryRequirements(device, resource.image, &requirements);
  auto type = vulkan_find_memory_type(physical, requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
  if (!type) return std::unexpected(type.error());
  const VkMemoryAllocateInfo memory{.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
      .allocationSize = requirements.size, .memoryTypeIndex = *type};
  VkDeviceMemory allocation = VK_NULL_HANDLE;
  if (auto ok = require_vk_success(vkAllocateMemory(device, &memory, nullptr, &allocation),
          "vkAllocateMemory for offscreen attachment failed"); !ok) return ok;
  resource.memory = allocation;
  if (source == VulkanDepthSource::scene)
    vulkan_scene_image_allocated(depth ? detail::SceneImage::depth : detail::SceneImage::color, allocation);
  else mesh_image(depth, allocation, true);
  if (auto ok = require_vk_success(vkBindImageMemory(device, resource.image, resource.memory, 0),
          "vkBindImageMemory for offscreen attachment failed"); !ok) return ok;
  auto view = vulkan_image_texture_view_create_info(resource.image, format);
  if (depth) view.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
  return require_vk_success(vkCreateImageView(device, &view, nullptr, &resource.image_view),
                            "vkCreateImageView for offscreen attachment failed");
}
} // namespace

bool VulkanDepthTarget::matches(VkExtent2D extent) const {
  return framebuffer && color.extent.width == extent.width && color.extent.height == extent.height;
}

void VulkanDepthTarget::release(VkDevice device) {
  if (framebuffer) vkDestroyFramebuffer(device, framebuffer, nullptr);
  framebuffer = VK_NULL_HANDLE;
  if (source == VulkanDepthSource::scene) {
    vulkan_release_scene_image(device, detail::SceneImage::depth, depth);
    vulkan_release_scene_image(device, detail::SceneImage::color, color);
  } else {
    const auto depth_key = depth.memory, color_key = color.memory;
    vulkan_destroy_image_texture_resource(device, depth);
    vulkan_destroy_image_texture_resource(device, color);
    mesh_image(true, depth_key, false);
    mesh_image(false, color_key, false);
  }
  vulkan_destroy_frame_geometry_buffer(device, vertices);
  vulkan_destroy_frame_geometry_buffer(device, indices);
}

Result<void> VulkanDepthPass::create_target(VkPhysicalDevice physical, VkDevice device, VkExtent2D extent,
                                            VulkanDepthTarget& target) const {
  target.source = source;
  if (auto ok = attachment(physical, device, extent, VK_FORMAT_R8G8B8A8_UNORM, source, false, target.color); !ok)
    return ok;
  if (auto ok = attachment(physical, device, extent, depth_format, source, true, target.depth); !ok) return ok;
  const VkImageView views[]{target.color.image_view, target.depth.image_view};
  const VkFramebufferCreateInfo info{.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
      .renderPass = pass, .attachmentCount = 2, .pAttachments = views,
      .width = extent.width, .height = extent.height, .layers = 1};
  if (auto ok = require_vk_success(vkCreateFramebuffer(device, &info, nullptr, &target.framebuffer),
          "vkCreateFramebuffer for offscreen depth pass failed"); !ok) return ok;
  return vulkan_bind_image_texture_resource_descriptors(device, descriptors, target.color);
}

} // namespace cgpui
