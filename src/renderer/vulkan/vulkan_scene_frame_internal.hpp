#pragma once

#include "vulkan_depth_pass_internal.hpp"

namespace cgpui {
class ScenePass;
class SceneTexture;

// The atlas has its own identity: camera snapshots may expire while their
// immutable texture stays live. The staging buffer lives until the next fence.
struct VulkanSceneAtlas {
  VulkanImageTextureResource image;
  std::weak_ptr<const SceneTexture> committed;
  VkBuffer staging = VK_NULL_HANDLE;
  VkDeviceMemory memory = VK_NULL_HANDLE;

  Result<void> prepare(VkPhysicalDevice physical, VkDevice device,
                       const VulkanImageTextureResources& descriptors, const ScenePass& scene);
  void record(VkCommandBuffer commands) const;
  void commit(const ScenePass& scene);
  void retire_staging(VkDevice device);
  void release(VkDevice device);
};

// Private color/depth pairs. The asset id and the regular bitmap cache are
// deliberately unrelated to target ownership. Valid only on this VkDevice.
struct VulkanSceneTarget : VulkanDepthTarget {
  VulkanSceneAtlas atlas;
  std::weak_ptr<const ScenePass> committed;
  std::shared_ptr<const ScenePass> scheduled;
  bool render = false;

  void release(VkDevice device);
};

struct VulkanSceneFrame : VulkanDepthPass {
  VkPipeline pipeline = VK_NULL_HANDLE;
  std::vector<VulkanSceneTarget> targets;

  // Called after the sole graphics fence; no pending command references the
  // target, its geometry buffers, or its descriptors while they are updated.
  Result<void> prepare(VkPhysicalDevice physical, VkDevice device, const VkPhysicalDeviceLimits& limits,
                       VkExtent2D surface, std::span<const ImageDraw> draws);
  const VulkanImageTextureResource* texture(const ImageDraw& draw) const;
  void record(VkCommandBuffer commands) const;
  void commit();
  void release(VkDevice device);

 private:
  Result<void> create_pass(VkPhysicalDevice physical, VkDevice device, const ScenePass& scene);
  Result<void> create_pipeline(VkDevice device, const ScenePass& scene);
};
} // namespace cgpui
