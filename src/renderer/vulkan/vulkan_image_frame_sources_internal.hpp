#pragma once

#include "vulkan_platform_internal.hpp"

namespace cgpui {
struct VulkanSceneFrame;
struct VulkanFilterFrame;
struct VulkanMeshFrame;
struct VulkanComputeFrame;
struct VulkanNativeFrame;

// A draw belongs either to the bitmap cache or one private producer.
// Leave the original ordered span intact for vertex upload and UI clipping.
struct VulkanImageFrameSources {
  explicit VulkanImageFrameSources(std::span<const ImageDraw> draws);
  std::span<const ImageDraw> bitmaps() const;
  bool scenes = false, filters = false, meshes = false, computes = false, native = false;

 private:
  std::span<const ImageDraw> all;
  std::vector<ImageDraw> ordinary;
};

struct VulkanOffscreenImages {
  const VulkanSceneFrame* scenes = nullptr;
  const VulkanFilterFrame* filters = nullptr;
  const VulkanMeshFrame* meshes = nullptr;
  const VulkanComputeFrame* computes = nullptr;
  const VulkanNativeFrame* native = nullptr;
};

} // namespace cgpui
