#pragma once

#include "cgpui/renderer/effect_draw.hpp"
#include "vulkan_rounded_rect_draw_recording_internal.hpp"

namespace cgpui {

struct VulkanEffectPipeline {
  std::weak_ptr<const EffectProgram> program;
  VulkanRoundedRectPipelineResources resources;
};

struct VulkanCustomEffects {
  std::vector<VulkanEffectPipeline> cache;
  VulkanRoundedRectBufferResources buffers;
  // Non-owning pipeline handles, indexed by the effect command within this frame.
  struct Binding {
    VulkanRoundedRectPipelineResources pipeline;
    RectDrawRange range;
  };
  std::vector<Binding> bindings;

  Result<void> prepare(VkPhysicalDevice physical, VkDevice device, VkRenderPass pass,
                       VkExtent2D extent, DpiScale scale, std::span<const EffectDraw> effects);
  void record(VkCommandBuffer commands, VkExtent2D extent, std::size_t index) const;
  void release_pipelines(VkDevice device);
};

} // namespace cgpui
