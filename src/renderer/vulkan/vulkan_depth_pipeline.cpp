#include "vulkan_depth_pass_internal.hpp"
#include "vulkan_image_pipeline_internal.hpp"

namespace cgpui {

Result<void> VulkanDepthPass::create_depth_pipeline(VkDevice device, std::span<const std::uint32_t> vertex,
    std::span<const std::uint32_t> fragment, const VkVertexInputBindingDescription& binding,
    std::span<const VkVertexInputAttributeDescription> attributes,
    const VkPipelineDepthStencilStateCreateInfo& depth,
    const VkPipelineColorBlendAttachmentState& write, VkPipelineLayout pipeline_layout, VkPipeline& pipeline) const {
  VulkanImageShaderModules modules;
  if (auto ok = vulkan_create_image_shader_modules(device, modules, vertex, fragment); !ok) return ok;
  const auto stages = vulkan_image_shader_stage_create_infos(modules);
  const VkPipelineVertexInputStateCreateInfo input{
      .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
      .vertexBindingDescriptionCount = 1, .pVertexBindingDescriptions = &binding,
      .vertexAttributeDescriptionCount = static_cast<std::uint32_t>(attributes.size()),
      .pVertexAttributeDescriptions = attributes.data()};
  const auto assembly = vulkan_image_pipeline_input_assembly_state();
  const auto viewport = vulkan_image_pipeline_viewport_state();
  const auto raster = vulkan_image_pipeline_rasterization_state();
  const auto samples = vulkan_image_pipeline_multisample_state();
  const VkPipelineColorBlendStateCreateInfo blend{.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
      .attachmentCount = 1, .pAttachments = &write};
  const auto states = vulkan_image_pipeline_dynamic_states();
  const VkPipelineDynamicStateCreateInfo dynamic{.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
      .dynamicStateCount = static_cast<std::uint32_t>(states.size()), .pDynamicStates = states.data()};
  const VkGraphicsPipelineCreateInfo info{
      .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
      .stageCount = static_cast<std::uint32_t>(stages.size()), .pStages = stages.data(),
      .pVertexInputState = &input, .pInputAssemblyState = &assembly, .pViewportState = &viewport,
      .pRasterizationState = &raster, .pMultisampleState = &samples, .pDepthStencilState = &depth,
      .pColorBlendState = &blend, .pDynamicState = &dynamic, .layout = pipeline_layout, .renderPass = pass};
  const auto result = vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline);
  vulkan_destroy_image_shader_modules(device, modules);
  return require_vk_success(result, "vkCreateGraphicsPipelines for offscreen depth pass failed");
}

} // namespace cgpui
