#include "vulkan_mesh_frame_internal.hpp"
#include "vulkan_image_pipeline_internal.hpp"

namespace cgpui {

bool VulkanMeshPipeline::matches(const MeshPass& mesh) const {
  return program.lock() == mesh.program && layout == mesh.layout && depth == mesh.depth &&
         depth_write == mesh.depth_write && blend == mesh.blend;
}

Result<void> VulkanMeshFrame::create_pipeline(VkDevice device, const MeshPass& mesh, VkPipeline& out) const {
  const VkVertexInputBindingDescription binding{0, mesh.layout.stride, VK_VERTEX_INPUT_RATE_VERTEX};
  const VkVertexInputAttributeDescription attributes[]{
      {0, 0, VK_FORMAT_R32G32B32_SFLOAT, mesh.layout.position_offset},
      {1, 0, VK_FORMAT_R32G32B32A32_SFLOAT, mesh.layout.color_offset},
  };
  const VkCompareOp compare = mesh.depth == MeshDepth::less ? VK_COMPARE_OP_LESS :
      mesh.depth == MeshDepth::less_equal ? VK_COMPARE_OP_LESS_OR_EQUAL : VK_COMPARE_OP_ALWAYS;
  const VkPipelineDepthStencilStateCreateInfo depth{
      .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
      .depthTestEnable = VK_TRUE, .depthWriteEnable = mesh.depth_write, .depthCompareOp = compare};
  auto write = vulkan_image_pipeline_blend_attachment_state();
  write.blendEnable = mesh.blend == MeshBlend::source_over;
  // Blend straight RGB over the opaque clear; preserve alpha = 1 for UI sampling.
  write.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT;
  return create_depth_pipeline(device, mesh.program->spirv_vertex(), mesh.program->spirv_fragment(),
                               binding, attributes, depth, write, mesh.sampled() ? samples.layout : layout, out);
}

Result<void> VulkanMeshFrame::prepare_pipelines(VkDevice device) {
  static_assert(sizeof(MeshPass::params) == 64);
  constexpr VkPushConstantRange range{stages, 0, sizeof(MeshPass::params)};
  if (!layout) {
    const VkPipelineLayoutCreateInfo info{.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .pushConstantRangeCount = 1, .pPushConstantRanges = &range};
    if (auto ok = require_vk_success(vkCreatePipelineLayout(device, &info, nullptr, &layout),
            "vkCreatePipelineLayout for mesh failed"); !ok) return ok;
  }
  // Prune before creating variants. The number of resident pipelines never
  // exceeds the visible target cap, even under continuous program replacement.
  std::erase_if(pipelines, [&](const VulkanMeshPipeline& entry) {
    if (std::ranges::any_of(targets, [&](const auto& target) { return entry.matches(*target.scheduled); }))
      return false;
    vkDestroyPipeline(device, entry.pipeline, nullptr);
    return true;
  });
  if (std::ranges::any_of(targets, [](const auto& target) { return target.scheduled->sampled(); })) {
    if (!samples.pool) {
      if (auto ok = samples.create(device, range); !ok) return ok;
    }
  } else if (samples.pool) {
    samples.release(device);
  }
  for (auto& target : targets) {
    const auto& mesh = *target.scheduled;
    const auto cached = std::ranges::find_if(pipelines, [&](const auto& entry) { return entry.matches(mesh); });
    if (cached != pipelines.end()) {
      target.pipeline = cached->pipeline;
      continue;
    }
    auto& entry = pipelines.emplace_back(VulkanMeshPipeline{
        mesh.program, mesh.layout, mesh.depth, mesh.depth_write, mesh.blend});
    if (auto ok = create_pipeline(device, mesh, entry.pipeline); !ok) return ok;
    target.pipeline = entry.pipeline;
  }
  return {};
}

} // namespace cgpui
