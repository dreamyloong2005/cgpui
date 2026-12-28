#include "provider_vulkan_internal.hpp"

#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
#include <bit>

namespace lab::external {
namespace {

void produce(VkCommandBuffer commands, void* payload) noexcept {
  auto& lease = *static_cast<vk::Lease*>(payload);
  if (!commands || !lease.texture || !lease.staging) {
    ++lease.counts->errors;
    return;
  }
  VkImageMemoryBarrier transition{
      .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
      .dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
      .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
      .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
      .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .image = lease.texture,
      .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
  lease.barrier(commands, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                0, 0, nullptr, 0, nullptr, 1, &transition);
  const VkBufferImageCopy region{
      .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = lease.extent};
  lease.copy(commands, lease.staging, lease.texture, transition.newLayout, 1, &region);
  transition.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
  transition.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
  transition.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
  transition.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
  lease.barrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                0, 0, nullptr, 0, nullptr, 1, &transition);
  ++lease.counts->recorded;
}

} // namespace

cgpui::VulkanExternalImage acquire_vulkan(const cgpui::VulkanImageRequest& request, void* data) noexcept {
  using namespace cgpui;
  auto& source = *static_cast<Source*>(data);
  try {
    const auto packet = source.poll();
    if (packet.status == ExternalImageStatus::pending || packet.status == ExternalImageStatus::closed)
      return {.status = packet.status};
    auto lease = std::make_shared<vk::Lease>();
    if (packet.frame && vk::upload(request, *packet.frame, packet.fault, *lease)) {
      lease->counts = source.counts;
      ++lease->counts->created;
      return {.status = ExternalImageStatus::record, .device = request.device,
              .image = std::bit_cast<std::uint64_t>(lease->texture),
              .width = lease->extent.width, .height = lease->extent.height,
              .format = static_cast<std::uint32_t>(lease->format), .lease = lease, .produce = produce};
    }
  } catch (...) {
    // No exception may cross the noexcept provider boundary.
  }
  ++source.counts->errors;
  return {.status = ExternalImageStatus::closed};
}

} // namespace lab::external
#endif
