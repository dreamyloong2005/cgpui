#pragma once

#include "vulkan_frame_draw_order_internal.hpp"

#include <vector>

namespace cgpui {

// The authored streams are already in device pixels. Lower text decorations
// into the solid buffer without changing the public batch keys. The order
// must keep absolute indices when split at a backdrop pass.
class VulkanFrameSolids {
 public:
  VulkanFrameSolids(std::span<const VulkanFrameDrawOrderEntry> authored,
                    std::span<const SolidRect> solids,
                    std::span<const TextSelectionDraw> selections,
                    std::span<const TextCaretDraw> carets);
  VulkanFrameSolids(const VulkanFrameSolids&) = delete;
  VulkanFrameSolids& operator=(const VulkanFrameSolids&) = delete;

  std::span<const SolidRect> rects;
  std::span<const VulkanFrameDrawOrderEntry> order;

 private:
  std::vector<SolidRect> merged_;
  std::vector<VulkanFrameDrawOrderEntry> resolved_;
};

} // namespace cgpui
