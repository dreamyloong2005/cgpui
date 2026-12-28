#include "vulkan_damage_profile_internal.hpp"

#include <limits>

namespace cgpui_test::damage_profile {

Recording* find(VkCommandBuffer buffer, bool create) {
  for (auto& entry : active->buffers)
    if (entry.buffer == buffer) return &entry;
  if (create) for (auto& entry : active->buffers)
    if (!entry.buffer) return &entry;
  active->valid = false;
  return nullptr;
}

namespace {
VKAPI_ATTR VkResult VKAPI_CALL begin(VkCommandBuffer buffer, const VkCommandBufferBeginInfo* info) {
  auto& s = *active;
  const auto result = s.real.vkBeginCommandBuffer(buffer, info);
  if (!s.current || result != VK_SUCCESS) return result;
  if (!s.acquired || s.pending || s.submitted) {
    s.valid = false;
    return result;
  }
  if (auto* entry = find(buffer, true)) {
    *entry = {.buffer = buffer, .epoch = s.epoch, .image = s.current->image};
    s.queries.begin(buffer);
  }
  return result;
}

VKAPI_ATTR VkResult VKAPI_CALL end(VkCommandBuffer buffer) {
  auto& s = *active;
  auto* entry = s.current ? find(buffer) : nullptr;
  if (entry) s.queries.end(buffer);
  const auto result = s.real.vkEndCommandBuffer(buffer);
  if (entry) entry->ended = result == VK_SUCCESS && entry->epoch == s.epoch;
  return result;
}

VKAPI_ATTR void VKAPI_CALL render(VkCommandBuffer buffer, const VkRenderPassBeginInfo* info,
                                 VkSubpassContents contents) {
  active->real.vkCmdBeginRenderPass(buffer, info, contents);
  if (active->current) if (auto* entry = find(buffer)) {
    ++entry->passes;
    entry->area = info->renderArea;
  }
}

VKAPI_ATTR void VKAPI_CALL draw(VkCommandBuffer buffer, std::uint32_t count, std::uint32_t instances,
                               std::uint32_t start, std::int32_t offset, std::uint32_t base) {
  active->real.vkCmdDrawIndexed(buffer, count, instances, start, offset, base);
  if (active->current) if (auto* entry = find(buffer)) ++entry->draws;
}

VKAPI_ATTR void VKAPI_CALL draw_vertices(VkCommandBuffer buffer, std::uint32_t count,
                                        std::uint32_t instances, std::uint32_t start, std::uint32_t base) {
  active->real.vkCmdDraw(buffer, count, instances, start, base);
  if (active->current) if (auto* entry = find(buffer)) ++entry->draws;
}

VKAPI_ATTR void VKAPI_CALL upload(VkCommandBuffer buffer, VkBuffer source, VkImage target,
                                 VkImageLayout layout, std::uint32_t count, const VkBufferImageCopy* areas) {
  active->real.vkCmdCopyBufferToImage(buffer, source, target, layout, count, areas);
  if (active->current) if (auto* entry = find(buffer)) ++entry->copies;
}

VKAPI_ATTR void VKAPI_CALL download(VkCommandBuffer buffer, VkImage source, VkImageLayout layout,
                                   VkBuffer target, std::uint32_t count, const VkBufferImageCopy* areas) {
  active->real.vkCmdCopyImageToBuffer(buffer, source, layout, target, count, areas);
  // A readback can never stand in for an expected warmup upload.
  if (active->current) active->valid = false;
}

VKAPI_ATTR VkResult VKAPI_CALL map_memory(VkDevice device, VkDeviceMemory memory, VkDeviceSize offset,
                                        VkDeviceSize size, VkMemoryMapFlags flags, void** data) {
  auto& s = *active;
  const auto result = s.real.vkMapMemory(device, memory, offset, size, flags, data);
  if (s.current && result == VK_SUCCESS) {
    if (device != s.device || size == VK_WHOLE_SIZE ||
        size > std::numeric_limits<std::uint64_t>::max() - s.current->map_bytes) s.valid = false;
    else s.current->map_bytes += size;
  }
  return result;
}
} // namespace

void install_commands() {
  cgpui::vkBeginCommandBuffer = begin;
  cgpui::vkEndCommandBuffer = end;
  cgpui::vkCmdBeginRenderPass = render;
  cgpui::vkCmdDrawIndexed = draw;
  cgpui::vkCmdDraw = draw_vertices;
  cgpui::vkCmdCopyBufferToImage = upload;
  cgpui::vkCmdCopyImageToBuffer = download;
  cgpui::vkMapMemory = map_memory;
}

} // namespace cgpui_test::damage_profile
