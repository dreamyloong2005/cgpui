#include "vulkan_scene_frame_internal.hpp"
#include "../scene_submission_internal.hpp"

namespace cgpui {

const VulkanImageTextureResource* VulkanSceneFrame::texture(const ImageDraw& draw) const {
  for (const auto& target : targets) {
    if (target.scheduled == draw.scene && target.matches({draw.asset.pixel_width, draw.asset.pixel_height}))
      return &target.color;
  }
  return nullptr;
}

void VulkanSceneFrame::record(VkCommandBuffer commands) const {
  for (const auto& target : targets) {
    if (!target.render) continue;
    target.atlas.record(commands);
    const auto& scene = *target.scheduled;
    target.begin(commands, pass, pipeline, scene.clear);
    vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1,
                            &target.atlas.image.linear_descriptor_set, 0, nullptr);
    vkCmdPushConstants(commands, layout, VK_SHADER_STAGE_VERTEX_BIT, 0,
                       sizeof(ScenePass::Matrix), scene.clip_from_world.data());
    vkCmdDrawIndexed(commands, static_cast<std::uint32_t>(scene.indices.size()), 1, 0, 0, 0);
    vkCmdEndRenderPass(commands);
  }
}

void VulkanSceneFrame::commit() {
  // Only a successful queue submission makes a rendered color reusable. A
  // failed recording/acquisition leaves scheduled work outside this key.
  for (auto& target : targets) {
    if (target.render) {
      target.atlas.commit(*target.scheduled);
      target.committed = target.scheduled;
      detail::SceneSubmission::record_render(*target.scheduled);
    } else {
      detail::SceneSubmission::record_reuse(*target.scheduled);
    }
    target.scheduled.reset();
    target.render = false;
  }
}

} // namespace cgpui
