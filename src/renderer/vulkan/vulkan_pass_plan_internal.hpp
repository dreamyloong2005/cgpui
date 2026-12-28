#pragma once

#include "../compute_submission_internal.hpp"
#include "../filter_submission_internal.hpp"
#include "../mesh_submission_internal.hpp"
#include "../native_submission_internal.hpp"
#include "vulkan_platform_internal.hpp"

namespace cgpui {

// Only visible, distinct passes occupy slots. Explicit UI draws and graph
// dependencies share each producer's original budget, never image asset IDs.
template <class Handle, std::size_t Capacity>
struct VulkanPassBatch {
  std::array<Handle, Capacity> slots{};
  std::size_t count = 0;
  std::uint64_t pixels = 0;

  std::span<Handle> visible() { return std::span{slots}.first(count); }
};

struct VulkanPassPlan {
  VulkanPassBatch<ImageFilter::Handle, detail::max_frame_filters> filters;
  VulkanPassBatch<ComputePass::Handle, detail::max_frame_computes> computes;
  VulkanPassBatch<MeshPass::Handle, detail::max_frame_meshes> meshes;
  VulkanPassBatch<NativePass::Handle, detail::max_frame_native_passes> native;

  Result<void> collect(std::span<const ImageDraw> draws, VkExtent2D surface, const VkPhysicalDeviceLimits& limits);

 private:
  std::uint64_t inputs = 0;
  Result<void> add(const ImageFilter::Handle&, const VkPhysicalDeviceLimits&);
  Result<void> add(const ComputePass::Handle&, const VkPhysicalDeviceLimits&);
  Result<void> add(const MeshPass::Handle&, const VkPhysicalDeviceLimits&);
  Result<void> add(const NativePass::Handle&, const VkPhysicalDeviceLimits&);
};

} // namespace cgpui
