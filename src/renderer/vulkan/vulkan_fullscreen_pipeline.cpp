#include "vulkan_fullscreen_pipeline_internal.hpp"
#include "vulkan_image_pipeline_internal.hpp"

namespace cgpui {

Result<void> vulkan_create_fullscreen_pass(VkPhysicalDevice physical, VkDevice device,
                                           bool sampled_input, VkRenderPass& pass) {
  constexpr auto format = VK_FORMAT_R8G8B8A8_UNORM;
  VkFormatFeatureFlags required = VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT |
      VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
  if (sampled_input) required |= VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
  VkFormatProperties properties{};
  vkGetPhysicalDeviceFormatProperties(physical, format, &properties);
  if ((properties.optimalTilingFeatures & required) != required)
    return std::unexpected(vulkan_error(ErrorCode::renderer_initialization_failed,
        "Vulkan fullscreen pass requires sampleable RGBA8 color targets"));

  // Fixed S2 stages overwrite every pixel. S4 user fragments may discard,
  // so initialize the attachment before drawing. Readers can sample any
  // texel in the next stage; the dependency must not be framebuffer-local.
  const VkAttachmentDescription attachment{
      .format = format, .samples = VK_SAMPLE_COUNT_1_BIT,
      .loadOp = sampled_input ? VK_ATTACHMENT_LOAD_OP_DONT_CARE : VK_ATTACHMENT_LOAD_OP_CLEAR,
      .storeOp = VK_ATTACHMENT_STORE_OP_STORE, .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
      .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
      .finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
  const VkAttachmentReference color{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
  const VkSubpassDescription subpass{.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
      .colorAttachmentCount = 1, .pColorAttachments = &color};
  const VkSubpassDependency visible{
      .srcSubpass = 0, .dstSubpass = VK_SUBPASS_EXTERNAL,
      .srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
      .dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
      .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT};
  const VkRenderPassCreateInfo info{.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
      .attachmentCount = 1, .pAttachments = &attachment, .subpassCount = 1, .pSubpasses = &subpass,
      .dependencyCount = 1, .pDependencies = &visible};
  return require_vk_success(vkCreateRenderPass(device, &info, nullptr, &pass),
                            "vkCreateRenderPass for fullscreen pass failed");
}

Result<void> vulkan_create_fullscreen_pipeline(VkDevice device, VkRenderPass pass, VkPipelineLayout layout,
                                               std::span<const std::uint32_t> vertex,
                                               std::span<const std::uint32_t> fragment, VkPipeline& pipeline) {
  VulkanImageShaderModules modules;
  if (auto ok = vulkan_create_image_shader_modules(device, modules, vertex, fragment);
      !ok) return ok;
  const auto stages = vulkan_image_shader_stage_create_infos(modules);
  const VkPipelineVertexInputStateCreateInfo input{
      .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
  const auto assembly = vulkan_image_pipeline_input_assembly_state();
  const auto viewport = vulkan_image_pipeline_viewport_state();
  const auto raster = vulkan_image_pipeline_rasterization_state();
  const auto samples = vulkan_image_pipeline_multisample_state();
  auto write = vulkan_image_pipeline_blend_attachment_state();
  write.blendEnable = VK_FALSE;
  const VkPipelineColorBlendStateCreateInfo blend{.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
      .attachmentCount = 1, .pAttachments = &write};
  const auto states = vulkan_image_pipeline_dynamic_states();
  const VkPipelineDynamicStateCreateInfo dynamic{.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
      .dynamicStateCount = static_cast<std::uint32_t>(states.size()), .pDynamicStates = states.data()};
  const VkGraphicsPipelineCreateInfo info{
      .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
      .stageCount = static_cast<std::uint32_t>(stages.size()), .pStages = stages.data(),
      .pVertexInputState = &input, .pInputAssemblyState = &assembly, .pViewportState = &viewport,
      .pRasterizationState = &raster, .pMultisampleState = &samples, .pColorBlendState = &blend,
      .pDynamicState = &dynamic, .layout = layout, .renderPass = pass};
  const auto result = vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline);
  vulkan_destroy_image_shader_modules(device, modules);
  return require_vk_success(result, "vkCreateGraphicsPipelines for fullscreen pass failed");
}
} // namespace cgpui
