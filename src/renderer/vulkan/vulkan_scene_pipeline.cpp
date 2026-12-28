#include "vulkan_scene_frame_internal.hpp"
#include "../scene_submission_internal.hpp"

#include <cstddef>

namespace cgpui {

Result<void> VulkanSceneFrame::create_pipeline(VkDevice device, const ScenePass& scene) {
  static_assert(sizeof(ScenePass::Matrix) == 64 && sizeof(SceneVertex) == 48 && offsetof(SceneVertex, uv) == 36);
  constexpr VkPushConstantRange matrix{VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(ScenePass::Matrix)};
  const VkPipelineLayoutCreateInfo layout_info{.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
      .setLayoutCount = 1, .pSetLayouts = &descriptors.descriptor_set_layout,
      .pushConstantRangeCount = 1, .pPushConstantRanges = &matrix};
  if (auto ok = require_vk_success(vkCreatePipelineLayout(device, &layout_info, nullptr, &layout),
          "vkCreatePipelineLayout for scene failed"); !ok) return ok;
  const auto& shaders = detail::SceneSubmission::programs(scene);

  constexpr VkVertexInputBindingDescription binding{0, sizeof(SceneVertex), VK_VERTEX_INPUT_RATE_VERTEX};
  constexpr VkVertexInputAttributeDescription attributes[]{
      {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(SceneVertex, position)},
      {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(SceneVertex, normal)},
      {2, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(SceneVertex, color)},
      {3, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(SceneVertex, uv)},
  };
  const VkPipelineDepthStencilStateCreateInfo depth{
      .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
      .depthTestEnable = VK_TRUE, .depthWriteEnable = VK_TRUE, .depthCompareOp = VK_COMPARE_OP_LESS};
  const VkPipelineColorBlendAttachmentState opaque{
      .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                        VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT};
  return create_depth_pipeline(device, shaders.vk_vertex, shaders.vk_fragment, binding, attributes,
                               depth, opaque, layout, pipeline);
}

} // namespace cgpui
