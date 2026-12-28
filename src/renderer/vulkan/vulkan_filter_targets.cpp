#include "vulkan_filter_frame_internal.hpp"

#include "../filter_image_observer_internal.hpp"
#include "cgpui/renderer/image_filter.hpp"
#include "vulkan_image_texture_descriptors_internal.hpp"

#include <bit>

namespace cgpui {
namespace {
using detail::FilterImage;

void notify(FilterImage kind, VkDeviceMemory memory, bool allocated) noexcept {
  if (auto* observer = detail::FilterImageObserver::current; observer && memory)
    observer->vulkan_memory(kind, std::bit_cast<std::uint64_t>(memory), allocated);
}

void retire(VkDevice device, FilterImage kind, VulkanImageTextureResource& image) {
  const auto memory = image.memory;
  vulkan_destroy_image_texture_resource(device, image);
  notify(kind, memory, false);
}

Result<void> framebuffer(VkDevice device, VkRenderPass pass, const VulkanImageTextureResource& target,
                         VkFramebuffer& result) {
  const VkFramebufferCreateInfo info{.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
      .renderPass = pass, .attachmentCount = 1, .pAttachments = &target.image_view,
      .width = target.extent.width, .height = target.extent.height, .layers = 1};
  return require_vk_success(vkCreateFramebuffer(device, &info, nullptr, &result),
                            "vkCreateFramebuffer for image filter failed");
}
} // namespace

Result<void> VulkanFilterTarget::prepare(VkPhysicalDevice physical, VkDevice device, VkRenderPass pass,
                                         const VulkanImageTextureResources& descriptors) {
  vulkan_destroy_image_staging(device, staging);
  if (uploaded.lock() == scheduled) return {};
  if (!source.image) {
    // The allocator needs a nonzero ID. None of these allocations is ever
    // inserted in an asset map or matched against a UI image ID.
    const ImageAssetDescriptor descriptor{.id = {1}, .pixel_width = scheduled->width,
        .pixel_height = scheduled->height, .format = ImageFormat::rgba8_unorm};
    const auto allocate = [&](FilterImage kind, VulkanImageTextureResource& image) -> Result<void> {
      const auto role = kind == FilterImage::source
          ? VulkanImageProducer::upload : VulkanImageProducer::color_attachment;
      auto created = vulkan_create_image_texture_resource(physical, device, descriptor, role);
      if (!created) return std::unexpected(created.error());
      image = *created;
      notify(kind, image.memory, true);
      return vulkan_bind_image_texture_resource_descriptors(device, descriptors, image);
    };
    if (auto ok = allocate(FilterImage::source, source); !ok) return ok;
    if (auto ok = allocate(FilterImage::scratch, scratch); !ok) return ok;
    if (auto ok = allocate(FilterImage::output, output); !ok) return ok;
    if (auto ok = framebuffer(device, pass, scratch, horizontal); !ok) return ok;
    if (auto ok = framebuffer(device, pass, output, vertical); !ok) return ok;
  }
  auto upload = vulkan_stage_image_bytes(physical, device, scheduled->rgba);
  if (!upload) return std::unexpected(upload.error());
  staging = *upload;
  if (auto* observer = detail::FilterImageObserver::current) observer->input_staged(scheduled->rgba.size());
  return {};
}

void VulkanFilterTarget::release(VkDevice device) {
  if (horizontal) vkDestroyFramebuffer(device, horizontal, nullptr);
  if (vertical) vkDestroyFramebuffer(device, vertical, nullptr);
  horizontal = vertical = VK_NULL_HANDLE;
  vulkan_destroy_image_staging(device, staging);
  retire(device, FilterImage::source, source);
  retire(device, FilterImage::scratch, scratch);
  retire(device, FilterImage::output, output);
  scheduled.reset();
  uploaded.reset();
}
} // namespace cgpui
