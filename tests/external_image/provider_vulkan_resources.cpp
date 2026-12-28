#include "provider_vulkan_internal.hpp"

#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include <bit>
#include <cstring>

namespace lab::external::vk {
namespace {

struct Loader {
#ifdef _WIN32
  // Use the renderer's loader, not a startup import for DX12-only runs.
  HMODULE module = GetModuleHandleW(L"vulkan-1.dll");
  template<class T> T symbol(const char* name) const noexcept {
    return module ? std::bit_cast<T>(GetProcAddress(module, name)) : nullptr;
  }
  PFN_vkGetDeviceProcAddr resolve = symbol<PFN_vkGetDeviceProcAddr>("vkGetDeviceProcAddr");
  PFN_vkGetPhysicalDeviceMemoryProperties properties =
      symbol<PFN_vkGetPhysicalDeviceMemoryProperties>("vkGetPhysicalDeviceMemoryProperties");
#else
  PFN_vkGetDeviceProcAddr resolve = vkGetDeviceProcAddr;
  PFN_vkGetPhysicalDeviceMemoryProperties properties = vkGetPhysicalDeviceMemoryProperties;
#endif
};

} // namespace

Lease::~Lease() {
  if (staging) destroy_buffer(device, staging, nullptr);
  if (texture) destroy_image(device, texture, nullptr);
  if (staging_memory) free_memory(device, staging_memory, nullptr);
  if (texture_memory) free_memory(device, texture_memory, nullptr);
  if (counts) ++counts->retired;
}

bool upload(const cgpui::VulkanImageRequest& request, const Frame& frame, Fault fault, Lease& lease) noexcept {
  const auto device = request.device;
  if (!device || !request.physical || !frame.width || !frame.height ||
      frame.pixels.size() % 4 || frame.pixels.size() / 4 != std::uint64_t(frame.width) * frame.height)
    return false;
  const Loader loader{};
  if (!loader.resolve || !loader.properties) return false;
#define LOAD(name) std::bit_cast<PFN_##name>(loader.resolve(device, #name))
  lease.destroy_image = LOAD(vkDestroyImage);
  lease.destroy_buffer = LOAD(vkDestroyBuffer);
  lease.free_memory = LOAD(vkFreeMemory);
  lease.barrier = LOAD(vkCmdPipelineBarrier);
  lease.copy = LOAD(vkCmdCopyBufferToImage);
  const auto create_image = LOAD(vkCreateImage);
  const auto create_buffer = LOAD(vkCreateBuffer);
  const auto image_requirements = LOAD(vkGetImageMemoryRequirements);
  const auto buffer_requirements = LOAD(vkGetBufferMemoryRequirements);
  const auto allocate_memory = LOAD(vkAllocateMemory);
  const auto bind_image = LOAD(vkBindImageMemory);
  const auto bind_buffer = LOAD(vkBindBufferMemory);
  const auto map = LOAD(vkMapMemory);
  const auto unmap = LOAD(vkUnmapMemory);
#undef LOAD
  if (!lease.destroy_image || !lease.destroy_buffer || !lease.free_memory || !lease.barrier || !lease.copy ||
      !create_image || !create_buffer || !image_requirements || !buffer_requirements || !allocate_memory ||
      !bind_image || !bind_buffer || !map || !unmap) return false;

  VkPhysicalDeviceMemoryProperties memory{};
  loader.properties(request.physical, &memory);
  const auto allocate = [&](VkMemoryRequirements req, VkMemoryPropertyFlags flags, VkDeviceMemory& out) {
    for (std::uint32_t i = 0; i < memory.memoryTypeCount; ++i) {
      if (!(req.memoryTypeBits & (1u << i)) || (memory.memoryTypes[i].propertyFlags & flags) != flags) continue;
      const VkMemoryAllocateInfo info{.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
                                      .allocationSize = req.size, .memoryTypeIndex = i};
      VkDeviceMemory allocation{};
      if (allocate_memory(device, &info, nullptr, &allocation) != VK_SUCCESS) return false;
      out = allocation;
      return true;
    }
    return false;
  };

  lease.device = device;
  lease.extent = {frame.width, frame.height, 1};
  lease.format = fault == Fault::format ? VK_FORMAT_B8G8R8A8_UNORM : VK_FORMAT_R8G8B8A8_UNORM;
  const VkImageCreateInfo image_info{
      .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D,
      .format = lease.format, .extent = lease.extent, .mipLevels = 1, .arrayLayers = 1,
      .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL,
      .usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
      .sharingMode = VK_SHARING_MODE_EXCLUSIVE, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
  VkImage image{};
  if (create_image(device, &image_info, nullptr, &image) != VK_SUCCESS) return false;
  lease.texture = image;
  VkMemoryRequirements req{};
  image_requirements(device, image, &req);
  if (!allocate(req, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, lease.texture_memory) ||
      bind_image(device, image, lease.texture_memory, 0) != VK_SUCCESS) return false;

  const VkBufferCreateInfo buffer_info{
      .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = frame.pixels.size(),
      .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT, .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
  VkBuffer buffer{};
  if (create_buffer(device, &buffer_info, nullptr, &buffer) != VK_SUCCESS) return false;
  lease.staging = buffer;
  buffer_requirements(device, buffer, &req);
  if (!allocate(req, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                lease.staging_memory) ||
      bind_buffer(device, buffer, lease.staging_memory, 0) != VK_SUCCESS) return false;
  void* data = nullptr;
  if (map(device, lease.staging_memory, 0, buffer_info.size, 0, &data) != VK_SUCCESS) return false;
  std::memcpy(data, frame.pixels.data(), frame.pixels.size());
  unmap(device, lease.staging_memory);
  return true;
}

} // namespace lab::external::vk
#endif
