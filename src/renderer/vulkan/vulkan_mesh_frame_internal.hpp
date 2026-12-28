#pragma once

#include "vulkan_depth_pass_internal.hpp"
#include "../mesh_submission_internal.hpp"

namespace cgpui {
struct VulkanComputeFrame;
struct VulkanFilterFrame;

struct VulkanMeshTarget : VulkanDepthTarget {
  std::weak_ptr<const MeshPass> committed;
  MeshPass::Handle scheduled;
  VkPipeline pipeline = VK_NULL_HANDLE; // borrowed from this frame's live pipeline set
  bool render = false;
};

struct VulkanMeshPipeline {
  std::weak_ptr<const MeshProgram> program;
  MeshLayout layout;
  MeshDepth depth;
  bool depth_write;
  MeshBlend blend;
  VkPipeline pipeline = VK_NULL_HANDLE;

  bool matches(const MeshPass& mesh) const;
};

// S5 has one samplerless read-only fragment input. S3 keeps its empty
// descriptor layout and never creates this pool on its own.
struct VulkanMeshSamples {
  VkDescriptorSetLayout images = VK_NULL_HANDLE;
  VkPipelineLayout layout = VK_NULL_HANDLE;
  VkDescriptorPool pool = VK_NULL_HANDLE;
  std::array<VkDescriptorSet, detail::max_frame_meshes> sets{};
  std::array<std::size_t, detail::max_frame_meshes> order{};

  Result<void> create(VkDevice device, const VkPushConstantRange& range);
  Result<void> bind(VkDevice device, std::span<const VulkanMeshTarget> targets,
                    std::span<const MeshPass::Handle> requests,
                    const VulkanFilterFrame& filters, const VulkanComputeFrame& computes);
  void release(VkDevice device);
};

struct VulkanMeshFrame : VulkanDepthPass {
  std::vector<VulkanMeshTarget> targets;

  // Preparation, including any eviction, runs after the graphics fence.
  Result<void> prepare(VkPhysicalDevice physical, VkDevice device, std::span<const MeshPass::Handle> requests,
                       const VulkanFilterFrame& filters, const VulkanComputeFrame& computes);
  const VulkanImageTextureResource* texture(const ImageDraw& draw) const;
  void record(VkCommandBuffer commands) const;
  void commit();
  void release(VkDevice device);

 private:
  std::vector<VulkanMeshPipeline> pipelines;
  VulkanMeshSamples samples;
  static constexpr VkShaderStageFlags stages = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
  Result<void> prepare_pipelines(VkDevice device);
  Result<void> create_pipeline(VkDevice device, const MeshPass& mesh, VkPipeline& out) const;
};

} // namespace cgpui
