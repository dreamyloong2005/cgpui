#include "vulkan_box_shadow_pipeline_internal.hpp"
#include "vulkan_indexed_pipeline_internal.hpp"

namespace cgpui {

Result<void> vulkan_create_box_shadow_pipeline_resources(
    VkDevice device,
    VkRenderPass render_pass,
    VulkanRoundedRectPipelineResources& resources) {
  const auto attributes = vulkan_box_shadow_vertex_attribute_descriptions();
  return vulkan_create_indexed_pipeline(device, render_pass,
      {vulkan_box_shadow_vertex_shader_spirv(), vulkan_box_shadow_fragment_shader_spirv(),
       vulkan_box_shadow_vertex_binding_description(), attributes}, resources);
}

} // namespace cgpui
