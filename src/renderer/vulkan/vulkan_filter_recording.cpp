#include "vulkan_filter_frame_internal.hpp"

#include "../filter_submission_internal.hpp"

namespace cgpui {
namespace {
void upload_source(VkCommandBuffer commands, const VulkanFilterTarget& target) {
  if (!target.staging.buffer) return;
  const auto& source = target.source;
  const auto transfer = vulkan_image_texture_upload_barrier(
      source.image, source.layout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
  vkCmdPipelineBarrier(commands, vulkan_image_texture_upload_source_stage(source.layout),
      VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &transfer);
  const VkBufferImageCopy copy{.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
      .imageExtent = {source.extent.width, source.extent.height, 1}};
  vkCmdCopyBufferToImage(commands, target.staging.buffer, source.image,
                         VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
  const auto sample = vulkan_image_texture_upload_barrier(
      source.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
      0, 0, nullptr, 0, nullptr, 1, &sample);
}

void record_axis(VkCommandBuffer commands, const VulkanFilterFrame& frame,
                 const VulkanImageTextureResource& from, VkFramebuffer to,
                 const detail::FilterConstants& constants) {
  const auto extent = from.extent;
  const VkRect2D area{{0, 0}, extent};
  const VkViewport viewport{0, 0, static_cast<float>(extent.width), static_cast<float>(extent.height), 0, 1};
  const VkRenderPassBeginInfo begin{.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
      .renderPass = frame.pass, .framebuffer = to, .renderArea = area};
  vkCmdBeginRenderPass(commands, &begin, VK_SUBPASS_CONTENTS_INLINE);
  vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, frame.pipeline);
  vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, frame.layout,
                          0, 1, &from.nearest_descriptor_set, 0, nullptr);
  vkCmdSetViewport(commands, 0, 1, &viewport);
  vkCmdSetScissor(commands, 0, 1, &area);
  vkCmdPushConstants(commands, frame.layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(constants), &constants);
  vkCmdDraw(commands, 3, 1, 0, 0);
  vkCmdEndRenderPass(commands);
}
} // namespace

void VulkanFilterFrame::record(VkCommandBuffer commands) const {
  for (const auto& target : targets) {
    upload_source(commands, target);
    record_axis(commands, *this, target.source, target.horizontal,
                detail::FilterSubmission::constants(*target.scheduled, false));
    record_axis(commands, *this, target.scratch, target.vertical,
                detail::FilterSubmission::constants(*target.scheduled, true));
  }
}
} // namespace cgpui
