#pragma once

#include "vulkan_backdrop_blur_recording_internal.hpp"
#include "vulkan_box_shadow_pipeline_internal.hpp"
#include "vulkan_custom_effects_internal.hpp"
#include "vulkan_image_frame_sources_internal.hpp"

namespace cgpui {

// Per-frame effect state handed to command recording.
struct VulkanFrameEffects {
  VulkanBoxShadowDrawResources box_shadow;
  VulkanBackdropBlurFrame backdrop_blur;
  const VulkanCustomEffects* custom = nullptr;
  const VulkanSceneFrame* scenes = nullptr;
  const VulkanFilterFrame* filters = nullptr;
  const VulkanMeshFrame* meshes = nullptr;
  const VulkanComputeFrame* computes = nullptr;
  const VulkanNativeFrame* native = nullptr;
};

} // namespace cgpui
