#include "vulkan_mesh_frame_internal.hpp"

#include "vulkan_pass_plan_internal.hpp"

namespace cgpui {
namespace {
bool fits(const MeshPass& mesh, const VkPhysicalDeviceLimits& limits) {
  return mesh.width <= limits.maxImageDimension2D && mesh.height <= limits.maxImageDimension2D &&
         mesh.width <= limits.maxFramebufferWidth && mesh.height <= limits.maxFramebufferHeight &&
         mesh.width <= limits.maxViewportDimensions[0] && mesh.height <= limits.maxViewportDimensions[1] &&
         mesh.layout.stride <= limits.maxVertexInputBindingStride &&
         mesh.layout.position_offset <= limits.maxVertexInputAttributeOffset &&
         mesh.layout.color_offset <= limits.maxVertexInputAttributeOffset;
}

Result<void> upload_geometry(VkPhysicalDevice physical, VkDevice device, VulkanMeshTarget& target) {
  const auto& mesh = *target.scheduled;
  // Do not let an aborted submission publish the previous color as a hit
  // after replacing either of the buffers on this slot.
  target.committed.reset();
  if (auto ok = vulkan_upload_frame_geometry_buffer(physical, device, mesh.vertices.data(),
          mesh.vertices.size() * sizeof(float), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, target.vertices); !ok)
    return ok;
  return vulkan_upload_frame_geometry_buffer(physical, device, mesh.indices.data(),
      mesh.indices.size() * sizeof(std::uint32_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT, target.indices);
}
} // namespace

Result<void> VulkanPassPlan::add(const MeshPass::Handle& mesh, const VkPhysicalDeviceLimits& limits) {
  if (std::ranges::contains(meshes.visible(), mesh)) return {};
  if (mesh->program->spirv_vertex().empty())
    return std::unexpected(vulkan_error(ErrorCode::unsupported_platform, "Missing Vulkan mesh target"));
  if (!fits(*mesh, limits))
    return std::unexpected(vulkan_error(ErrorCode::invalid_argument, "Vulkan mesh exceeds device limits"));
  meshes.pixels += std::uint64_t(mesh->width) * mesh->height;
  if (meshes.count == meshes.slots.size() || meshes.pixels > detail::max_mesh_pixels)
    return std::unexpected(vulkan_error(ErrorCode::invalid_argument, "Vulkan mesh target budget exceeded"));
  meshes.slots[meshes.count++] = mesh;
  return {};
}

Result<void> VulkanMeshFrame::prepare(VkPhysicalDevice physical, VkDevice device,
    std::span<const MeshPass::Handle> requests, const VulkanFilterFrame& filters, const VulkanComputeFrame& computes) {
  if (requests.empty()) {
    if (pass) release(device);
    return {};
  }
  if (!pass) {
    if (auto ok = create(physical, device, VulkanDepthSource::mesh); !ok) {
      release(device);
      return ok;
    }
    targets.reserve(detail::max_frame_meshes);
    pipelines.reserve(detail::max_frame_meshes);
  }
  for (auto& target : targets) target.scheduled.reset();
  std::array<bool, detail::max_frame_meshes> assigned{};
  // First reserve all matching immutable snapshots irrespective of draw
  // order. Then recycle same-sized attachments for changed snapshots.
  for (bool exact : {true, false}) {
    for (std::size_t i = 0; i < requests.size(); ++i) {
      if (assigned[i]) continue;
      const auto& mesh = requests[i];
      for (auto& target : targets) {
        if (target.scheduled || !target.matches({mesh->width, mesh->height})) continue;
        if (exact && target.committed.lock() != mesh) continue;
        target.scheduled = mesh;
        target.render = !exact || mesh->sampled();
        assigned[i] = true;
        break;
      }
    }
  }
  for (auto& target : targets)
    if (!target.scheduled) target.release(device);
  std::erase_if(targets, [](const auto& target) { return !target.scheduled; });
  for (std::size_t i = 0; i < requests.size(); ++i) {
    if (assigned[i]) continue;
    const auto& mesh = requests[i];
    auto& target = targets.emplace_back();
    if (auto ok = create_target(physical, device, {mesh->width, mesh->height}, target); !ok) {
      release(device);
      return ok;
    }
    target.scheduled = mesh;
    target.render = true;
  }
  if (auto ok = prepare_pipelines(device); !ok) {
    release(device);
    return ok;
  }
  if (samples.pool) {
    if (auto ok = samples.bind(device, targets, requests, filters, computes); !ok) {
      release(device);
      return ok;
    }
  }
  for (auto& target : targets) {
    // An exact S5 hit can reuse geometry, never the previous result.
    if (!target.render || target.committed.lock() == target.scheduled) continue;
    if (auto ok = upload_geometry(physical, device, target); !ok) {
      release(device);
      return ok;
    }
  }
  return {};
}

void VulkanMeshFrame::release(VkDevice device) {
  for (auto& target : targets) target.release(device);
  targets.clear();
  for (const auto& entry : pipelines)
    if (entry.pipeline) vkDestroyPipeline(device, entry.pipeline, nullptr);
  pipelines.clear();
  samples.release(device);
  VulkanDepthPass::release(device);
}

} // namespace cgpui
