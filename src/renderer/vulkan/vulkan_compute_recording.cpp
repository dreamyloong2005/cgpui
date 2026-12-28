#include "vulkan_compute_frame_internal.hpp"
#include "../compute_submission_internal.hpp"

namespace cgpui {
namespace {
void barrier(VkCommandBuffer commands, const VulkanComputeBuffer& sums,
             VkPipelineStageFlags from, VkAccessFlags writes, VkPipelineStageFlags to, VkAccessFlags reads) {
  const VkBufferMemoryBarrier memory{.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,
      .srcAccessMask = writes, .dstAccessMask = reads,
      .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .buffer = sums.buffer, .offset = 0, .size = sums.bytes};
  vkCmdPipelineBarrier(commands, from, to, 0, 0, nullptr, 1, &memory, 0, nullptr);
}

void display(VkCommandBuffer commands, const VulkanComputeFrame& frame, const VulkanComputeTarget& target) {
  const auto extent = target.output.extent;
  const VkRect2D area{{0, 0}, extent};
  const VkViewport viewport{0, 0, static_cast<float>(extent.width), static_cast<float>(extent.height), 0, 1};
  const VkClearValue clear{};
  const VkRenderPassBeginInfo begin{.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
      .renderPass = frame.pass, .framebuffer = target.framebuffer, .renderArea = area,
      .clearValueCount = 1, .pClearValues = &clear};
  vkCmdBeginRenderPass(commands, &begin, VK_SUBPASS_CONTENTS_INLINE);
  vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, target.display);
  vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, frame.layout,
                          0, 1, &target.storage, 0, nullptr);
  vkCmdSetViewport(commands, 0, 1, &viewport);
  vkCmdSetScissor(commands, 0, 1, &area);
  vkCmdDraw(commands, 3, 1, 0, 0);
  vkCmdEndRenderPass(commands);
}
} // namespace

void VulkanComputeFrame::record(VkCommandBuffer commands) const {
  for (const auto& target : targets) {
    const auto& sums = target.sums;
    vkCmdFillBuffer(commands, sums.buffer, 0, sums.bytes, 0);
    barrier(commands, sums, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT,
            VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT);
    vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_COMPUTE, target.dispatch);
    vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_COMPUTE, layout,
                            0, 1, &target.storage, 0, nullptr);
    const auto constants = detail::ComputeSubmission::constants(*target.scheduled);
    static_assert(sizeof(constants) == 32);
    vkCmdPushConstants(commands, layout, stages, 0, sizeof(constants), constants.data());
    vkCmdDispatch(commands, target.scheduled->groups, 1, 1);
    // Untouched bins retain the fill value, so make both writers visible to the fragment shader.
    barrier(commands, sums, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT,
            VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_TRANSFER_WRITE_BIT,
            VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);
    display(commands, *this, target);
  }
}

} // namespace cgpui
