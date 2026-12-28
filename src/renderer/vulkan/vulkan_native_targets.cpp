#include "vulkan_native_frame_internal.hpp"

#include "../native_image_observer_internal.hpp"
#include "vulkan_image_texture_descriptors_internal.hpp"

#include <bit>

namespace cgpui {
namespace {
void observe(VkDeviceMemory memory, bool allocated) {
  if (auto* observer = detail::NativeImageObserver::current; observer && memory)
    observer->vulkan_memory(detail::NativeImage::output, std::bit_cast<std::uint64_t>(memory), allocated);
}
} // namespace

Result<void> VulkanNativeTarget::create(VkPhysicalDevice physical, VkDevice device, VkRenderPass pass,
                                         const VulkanImageTextureResources& descriptors) {
  // This private attachment never enters the bitmap cache.
  const ImageAssetDescriptor descriptor{.id = {1}, .pixel_width = scheduled->width,
      .pixel_height = scheduled->height, .format = ImageFormat::rgba8_unorm};
  auto created = vulkan_create_image_texture_resource(physical, device, descriptor,
                                                       VulkanImageProducer::color_attachment);
  if (!created) return std::unexpected(created.error());
  output = *created;
  observe(output.memory, true);
  if (auto ok = vulkan_bind_image_texture_resource_descriptors(device, descriptors, output); !ok) return ok;
  const VkFramebufferCreateInfo info{.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
      .renderPass = pass, .attachmentCount = 1, .pAttachments = &output.image_view,
      .width = scheduled->width, .height = scheduled->height, .layers = 1};
  VkFramebuffer result = VK_NULL_HANDLE;
  if (auto ok = require_vk_success(vkCreateFramebuffer(device, &info, nullptr, &result),
          "vkCreateFramebuffer for native pass failed"); !ok) return ok;
  framebuffer = result;
  return {};
}

void VulkanNativeTarget::release(VkDevice device) {
  if (framebuffer) vkDestroyFramebuffer(device, framebuffer, nullptr);
  const auto memory = output.memory;
  vulkan_destroy_image_texture_resource(device, output);
  observe(memory, false);
  external = {}; // Release the producer after the view, before the pass.
  *this = {};
}

void VulkanNativeFrame::retire_targets(VkDevice device) {
  // A failed view/allocation can retire the entire pass. Later UI-only
  // frames skip a missing pass, so evict its optional cache here too.
  if (owner) owner->prepare({});
  for (auto& target : targets) target.release(device);
  targets.clear();
  vulkan_destroy_image_texture_descriptor_resources(device, descriptors);
  if (pass) vkDestroyRenderPass(device, pass, nullptr);
  pass = VK_NULL_HANDLE;
  borrowed = VK_NULL_HANDLE;
}

} // namespace cgpui
