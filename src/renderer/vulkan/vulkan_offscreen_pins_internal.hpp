#pragma once

namespace cgpui {
struct VulkanSceneFrame;
struct VulkanFilterFrame;
struct VulkanMeshFrame;
struct VulkanComputeFrame;
struct VulkanNativeFrame;

// Scoped to a Present attempt, including failures after image preparation
// but before submission. Unsubmitted borrowed views follow their lease.
struct VulkanOffscreenPins {
  VulkanSceneFrame& scenes;
  VulkanFilterFrame& filters;
  VulkanMeshFrame& meshes;
  VulkanComputeFrame& computes;
  VulkanNativeFrame& native;
  ~VulkanOffscreenPins();
};

} // namespace cgpui
