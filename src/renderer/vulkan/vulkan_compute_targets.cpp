#include "vulkan_compute_frame_internal.hpp"

#include "../compute_resource_observer_internal.hpp"
#include "cgpui/renderer/compute_pass.hpp"
#include "vulkan_device_internal.hpp"
#include "vulkan_image_texture_descriptors_internal.hpp"

#include <bit>
#include <cstring>

namespace cgpui {
namespace {
using detail::ComputeResource;

void notify(ComputeResource kind, VkDeviceMemory memory, bool allocated) {
  if (auto* observer = detail::ComputeResourceObserver::current; observer && memory)
    observer->vulkan_memory(kind, std::bit_cast<std::uint64_t>(memory), allocated);
}

Result<void> buffer(VkPhysicalDevice physical, VkDevice device, VkDeviceSize bytes,
                    VulkanComputeBuffer& result, ComputeResource kind) {
  const bool sums = kind == ComputeResource::sums;
  VkBufferUsageFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
  if (sums) usage |= VK_BUFFER_USAGE_TRANSFER_DST_BIT;
  const VkBufferCreateInfo info{.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = bytes,
      .usage = usage, .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
  if (auto ok = require_vk_success(vkCreateBuffer(device, &info, nullptr, &result.buffer),
          "vkCreateBuffer for compute failed"); !ok) return ok;
  VkMemoryRequirements req{};
  vkGetBufferMemoryRequirements(device, result.buffer, &req);
  constexpr VkMemoryPropertyFlags host = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
  constexpr VkMemoryPropertyFlags local = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
  const auto flags = sums ? local : host;
  auto type = vulkan_find_memory_type(physical, req.memoryTypeBits, flags);
  if (!type) return std::unexpected(type.error());
  const VkMemoryAllocateInfo alloc{.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
      .allocationSize = req.size, .memoryTypeIndex = *type};
  VkDeviceMemory memory = VK_NULL_HANDLE;
  if (auto ok = require_vk_success(vkAllocateMemory(device, &alloc, nullptr, &memory),
          "vkAllocateMemory for compute failed"); !ok) return ok;
  result.memory = memory;
  result.bytes = bytes;
  notify(kind, memory, true);
  return require_vk_success(vkBindBufferMemory(device, result.buffer, memory, 0),
                            "vkBindBufferMemory for compute failed");
}

void destroy(VkDevice device, VulkanComputeBuffer& b, ComputeResource kind) {
  if (b.buffer) vkDestroyBuffer(device, b.buffer, nullptr);
  if (b.memory) vkFreeMemory(device, b.memory, nullptr);
  notify(kind, b.memory, false);
  b = {};
}
} // namespace

bool VulkanComputeTarget::matches(const ComputePass& job) const {
  return output.extent.width == job.width && output.extent.height == job.height &&
      input.bytes == job.input.size() * sizeof(std::uint32_t) &&
      sums.bytes == job.output_count * sizeof(std::uint32_t);
}

Result<void> VulkanComputeTarget::prepare(VkPhysicalDevice physical, VkDevice device,
                                          const VulkanComputeFrame& frame) {
  if (!storage) {
    if (auto ok = buffer(physical, device, scheduled->input.size() * sizeof(std::uint32_t),
            input, ComputeResource::input); !ok) return ok;
    if (auto ok = buffer(physical, device, scheduled->output_count * sizeof(std::uint32_t),
            sums, ComputeResource::sums); !ok) return ok;
    if (auto ok = bind_storage(device, frame); !ok) return ok;
    const ImageAssetDescriptor descriptor{.id = {1}, .pixel_width = scheduled->width,
        .pixel_height = scheduled->height, .format = ImageFormat::rgba8_unorm};
    auto created = vulkan_create_image_texture_resource(physical, device, descriptor,
        VulkanImageProducer::color_attachment);
    if (!created) return std::unexpected(created.error());
    output = *created;
    notify(ComputeResource::output, output.memory, true);
    if (auto ok = vulkan_bind_image_texture_resource_descriptors(device, frame.descriptors, output); !ok)
      return ok;
    const VkFramebufferCreateInfo info{.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
        .renderPass = frame.pass, .attachmentCount = 1, .pAttachments = &output.image_view,
        .width = scheduled->width, .height = scheduled->height, .layers = 1};
    if (auto ok = require_vk_success(vkCreateFramebuffer(device, &info, nullptr, &framebuffer),
            "vkCreateFramebuffer for compute failed"); !ok) return ok;
  }
  if (uploaded.lock() == scheduled) return {};
  // Replacing a submitted input also invalidates its identity if this
  // frame is later abandoned before queue submission.
  uploaded.reset();
  void* mapped = nullptr;
  if (auto ok = require_vk_success(vkMapMemory(device, input.memory, 0, input.bytes, 0, &mapped),
          "vkMapMemory for compute input failed"); !ok) return ok;
  std::memcpy(mapped, scheduled->input.data(), static_cast<std::size_t>(input.bytes));
  vkUnmapMemory(device, input.memory);
  if (auto* observer = detail::ComputeResourceObserver::current)
    observer->input_uploaded(static_cast<std::size_t>(input.bytes));
  return {};
}

void VulkanComputeTarget::release(VkDevice device, VkDescriptorPool pool) {
  if (storage) (void)vkFreeDescriptorSets(device, pool, 1, &storage);
  destroy(device, input, ComputeResource::input);
  destroy(device, sums, ComputeResource::sums);
  if (framebuffer) vkDestroyFramebuffer(device, framebuffer, nullptr);
  const auto memory = output.memory;
  vulkan_destroy_image_texture_resource(device, output);
  notify(ComputeResource::output, memory, false);
  *this = {};
}

} // namespace cgpui
