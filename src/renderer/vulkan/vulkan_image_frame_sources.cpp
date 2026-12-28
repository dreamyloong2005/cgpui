#include "vulkan_image_frame_sources_internal.hpp"

namespace cgpui {

VulkanImageFrameSources::VulkanImageFrameSources(std::span<const ImageDraw> draws) : all(draws) {
  for (const auto& draw : all) {
    scenes = scenes || draw.scene;
    filters = filters || draw.filter;
    meshes = meshes || draw.mesh;
    computes = computes || draw.compute;
    native = native || draw.native_pass;
  }
  if (scenes || filters || meshes || computes || native) {
    for (const auto& draw : all)
      if (!draw.scene && !draw.filter && !draw.mesh && !draw.compute && !draw.native_pass) ordinary.push_back(draw);
  }
}

std::span<const ImageDraw> VulkanImageFrameSources::bitmaps() const {
  if (scenes || filters || meshes || computes || native) return ordinary;
  return all;
}

} // namespace cgpui
