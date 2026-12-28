#include "vulkan_depth_pass_internal.hpp"

namespace cgpui {

void VulkanDepthTarget::begin(VkCommandBuffer commands, VkRenderPass pass, VkPipeline pipeline, Color clear) const {
  const auto extent = color.extent;
  const VkRect2D area{{0, 0}, extent};
  const VkViewport viewport{0, 0, static_cast<float>(extent.width), static_cast<float>(extent.height), 0, 1};
  VkClearValue values[2]{};
  values[0].color = {{clear.r, clear.g, clear.b, clear.a}};
  values[1].depthStencil = {1.0F, 0};
  const VkRenderPassBeginInfo info{.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
      .renderPass = pass, .framebuffer = framebuffer, .renderArea = area,
      .clearValueCount = 2, .pClearValues = values};
  vkCmdBeginRenderPass(commands, &info, VK_SUBPASS_CONTENTS_INLINE);
  vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
  vkCmdSetViewport(commands, 0, 1, &viewport);
  vkCmdSetScissor(commands, 0, 1, &area);
  constexpr VkDeviceSize offset = 0;
  vkCmdBindVertexBuffers(commands, 0, 1, &vertices.buffer, &offset);
  vkCmdBindIndexBuffer(commands, indices.buffer, 0, VK_INDEX_TYPE_UINT32);
}

} // namespace cgpui
