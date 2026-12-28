#include "vulkan_filter_frame_internal.hpp"

#include "../filter_submission_internal.hpp"
#include "vulkan_fullscreen_pipeline_internal.hpp"
#include "vulkan_image_pipeline_resources_internal.hpp"
#include "vulkan_image_texture_descriptors_internal.hpp"

namespace cgpui {
Result<void> VulkanFilterFrame::create_pipeline(VkPhysicalDevice physical, VkDevice device,
                                                const ImageFilter& filter) {
  if (auto ok = vulkan_create_fullscreen_pass(physical, device, true, pass); !ok) return ok;
  if (auto ok = vulkan_create_image_texture_descriptor_resources(device, descriptors); !ok) return ok;
  constexpr VkPushConstantRange range{VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(detail::FilterConstants)};
  const auto layout_info = vulkan_image_pipeline_layout_create_info(descriptors.descriptor_set_layout, range);
  if (auto ok = require_vk_success(vkCreatePipelineLayout(device, &layout_info, nullptr, &layout),
          "vkCreatePipelineLayout for image filter failed"); !ok) return ok;

  const auto& shaders = detail::FilterSubmission::programs(filter);
  return vulkan_create_fullscreen_pipeline(device, pass, layout, shaders.vk_vertex, shaders.vk_fragment, pipeline);
}
} // namespace cgpui
