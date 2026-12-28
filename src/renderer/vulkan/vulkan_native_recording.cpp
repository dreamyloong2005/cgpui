#include "vulkan_native_frame_internal.hpp"

#include <bit>

namespace cgpui {

void VulkanNativeFrame::record(VkCommandBuffer commands) const {
  for (const auto& target : targets) {
    const auto& image = target.external;
    if (image.image) {
      // Ready images are already synchronized. The producer of a recorded
      // image owns the write and its barrier, outside any UI render pass.
      if (image.status == ExternalImageStatus::record) image.produce(commands, image.lease.get());
      continue;
    }
    const auto extent = target.output.extent;
    const VkRect2D area{{0, 0}, extent};
    const VkViewport viewport{0, 0, static_cast<float>(extent.width), static_cast<float>(extent.height), 0, 1};
    const VkClearValue transparent{};
    const VkRenderPassBeginInfo begin{.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .renderPass = pass, .framebuffer = target.framebuffer, .renderArea = area,
        .clearValueCount = 1, .pClearValues = &transparent};
    vkCmdBeginRenderPass(commands, &begin, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdSetViewport(commands, 0, 1, &viewport);
    vkCmdSetScissor(commands, 0, 1, &area);
    // Pending/closed providers receive just the transparent clear.
    if (!detail::ExternalSubmission::external(*target.scheduled))
      detail::NativeSubmission::record(*target.scheduled, VulkanNativeContext{
          .device = borrowed, .commands = commands, .render_pass = std::bit_cast<std::uint64_t>(pass),
          .width = extent.width, .height = extent.height});
    // The shared fullscreen render pass transitions to SHADER_READ_ONLY
    // and makes color writes visible to fragment sampling by the UI.
    vkCmdEndRenderPass(commands);
  }
}

} // namespace cgpui
