#include "vulkan_compute_frame_internal.hpp"

#include "cgpui/renderer/compute_pass.hpp"
#include "vulkan_fullscreen_pipeline_internal.hpp"
#include "vulkan_image_pipeline_internal.hpp"

namespace cgpui {

Result<void> VulkanComputePipelines::create(VkDevice device, VkRenderPass pass, VkPipelineLayout layout,
                                           const ComputeProgram::Handle& source) {
  const auto module_info = vulkan_image_shader_module_create_info(source->spirv_compute());
  VkShaderModule module = VK_NULL_HANDLE;
  if (auto ok = require_vk_success(vkCreateShaderModule(device, &module_info, nullptr, &module),
          "vkCreateShaderModule for compute failed"); !ok) return ok;
  const VkComputePipelineCreateInfo info{
      .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
      .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = module, .pName = "main"},
      .layout = layout};
  const auto result = vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &info, nullptr, &dispatch);
  vkDestroyShaderModule(device, module, nullptr);
  if (auto ok = require_vk_success(result, "vkCreateComputePipelines for accumulation failed"); !ok) return ok;
  if (auto ok = vulkan_create_fullscreen_pipeline(device, pass, layout, source->spirv_vertex(),
          source->spirv_fragment(), display); !ok) return ok;
  program = source;
  return {};
}

void VulkanComputePipelines::release(VkDevice device) {
  if (dispatch) vkDestroyPipeline(device, dispatch, nullptr);
  if (display) vkDestroyPipeline(device, display, nullptr);
  *this = {};
}

Result<void> VulkanComputeFrame::prepare_pipelines(VkDevice device) {
  // Remove unused programs first, retaining live variants across reordering.
  // The number of entries is bounded by the distinct visible target cap.
  for (auto& entry : pipelines) {
    const auto source = entry.program.lock();
    if (source && std::ranges::any_of(targets, [&](const auto& target) {
          return target.scheduled->program == source;
        })) continue;
    entry.release(device);
  }
  std::erase_if(pipelines, [](const auto& entry) { return !entry.dispatch; });
  for (auto& target : targets) {
    const auto& source = target.scheduled->program;
    const auto found = std::ranges::find_if(pipelines, [&](const auto& entry) {
      return entry.program.lock() == source;
    });
    if (found == pipelines.end()) {
      auto& entry = pipelines.emplace_back();
      if (auto ok = entry.create(device, pass, layout, source); !ok) return ok;
      target.dispatch = entry.dispatch;
      target.display = entry.display;
    } else {
      target.dispatch = found->dispatch;
      target.display = found->display;
    }
  }
  return {};
}

} // namespace cgpui
