#include "vulkan_scene_frame_internal.hpp"

namespace cgpui {

Result<void> VulkanSceneFrame::create_pass(VkPhysicalDevice physical, VkDevice device, const ScenePass& scene) {
  if (auto ok = create(physical, device, VulkanDepthSource::scene); !ok) return ok;
  return create_pipeline(device, scene);
}

void VulkanSceneFrame::release(VkDevice device) {
  for (auto& target : targets) target.release(device);
  targets.clear();
  if (pipeline) vkDestroyPipeline(device, pipeline, nullptr);
  pipeline = VK_NULL_HANDLE;
  VulkanDepthPass::release(device);
}

} // namespace cgpui
