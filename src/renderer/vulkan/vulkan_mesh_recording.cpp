#include "vulkan_mesh_frame_internal.hpp"
#include "../mesh_submission_internal.hpp"

namespace cgpui {

const VulkanImageTextureResource* VulkanMeshFrame::texture(const ImageDraw& draw) const {
  for (const auto& target : targets)
    if (target.scheduled == draw.mesh) return &target.color;
  return nullptr;
}

void VulkanMeshFrame::record(VkCommandBuffer commands) const {
  // Physical attachment slots follow cache hits, not graph dependencies.
  for (std::size_t i = 0; i < targets.size(); ++i) {
    const auto& target = targets[samples.pool ? samples.order[i] : i];
    if (!target.render) continue;
    const auto& mesh = *target.scheduled;
    const auto active = mesh.sampled() ? samples.layout : layout;
    target.begin(commands, pass, target.pipeline, mesh.clear);
    if (mesh.sampled())
      vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, active, 0, 1, &samples.sets[i], 0, nullptr);
    vkCmdPushConstants(commands, active, stages, 0, sizeof(mesh.params), mesh.params.data());
    for (const auto& range : mesh.ranges)
      vkCmdDrawIndexed(commands, range.index_count, 1, range.first_index, 0, 0);
    vkCmdEndRenderPass(commands);
  }
}

void VulkanMeshFrame::commit() {
  for (auto& target : targets) {
    if (target.render) {
      target.committed = target.scheduled;
      detail::MeshSubmission::record_render(*target.scheduled);
    } else {
      detail::MeshSubmission::record_reuse(*target.scheduled);
    }
    target.scheduled.reset();
    target.render = false;
  }
}

} // namespace cgpui
