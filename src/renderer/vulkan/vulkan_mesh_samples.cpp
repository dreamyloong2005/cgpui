#include "vulkan_mesh_frame_internal.hpp"

#include "vulkan_compute_frame_internal.hpp"
#include "vulkan_filter_frame_internal.hpp"
#include "vulkan_image_pipeline_resources_internal.hpp"

namespace cgpui {
namespace {
constexpr auto sampled = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
constexpr std::uint32_t capacity = detail::max_frame_meshes;

VkImageView upstream(const MeshPass& mesh, std::span<const VulkanMeshTarget> targets,
                     std::span<const std::size_t> previous, const VulkanFilterFrame& filters,
                     const VulkanComputeFrame& computes) {
  if (mesh.filter_input) {
    for (const auto& target : filters.targets)
      if (target.scheduled == mesh.filter_input) return target.output.image_view;
  } else if (mesh.compute_input) {
    for (const auto& target : computes.targets)
      if (target.scheduled == mesh.compute_input) return target.output.image_view;
  } else if (mesh.mesh_input) {
    // Only an earlier node can be read. Never bind our own attachment.
    for (auto index : previous)
      if (targets[index].scheduled == mesh.mesh_input) return targets[index].color.image_view;
  }
  return VK_NULL_HANDLE;
}
} // namespace

Result<void> VulkanMeshSamples::create(VkDevice device, const VkPushConstantRange& range) {
  constexpr VkDescriptorSetLayoutBinding binding{0, sampled, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
  const VkDescriptorSetLayoutCreateInfo set{.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
      .bindingCount = 1, .pBindings = &binding};
  if (auto ok = require_vk_success(vkCreateDescriptorSetLayout(device, &set, nullptr, &images),
          "vkCreateDescriptorSetLayout for sampled mesh failed"); !ok) return ok;
  const auto info = vulkan_image_pipeline_layout_create_info(images, range);
  if (auto ok = require_vk_success(vkCreatePipelineLayout(device, &info, nullptr, &layout),
          "vkCreatePipelineLayout for sampled mesh failed"); !ok) return ok;
  constexpr VkDescriptorPoolSize size{sampled, capacity};
  const VkDescriptorPoolCreateInfo desc{.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
      .maxSets = capacity, .poolSizeCount = 1, .pPoolSizes = &size};
  if (auto ok = require_vk_success(vkCreateDescriptorPool(device, &desc, nullptr, &pool),
          "vkCreateDescriptorPool for sampled mesh failed"); !ok) return ok;
  std::array<VkDescriptorSetLayout, capacity> layouts;
  layouts.fill(images);
  const VkDescriptorSetAllocateInfo allocate{.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
      .descriptorPool = pool, .descriptorSetCount = capacity, .pSetLayouts = layouts.data()};
  return require_vk_success(vkAllocateDescriptorSets(device, &allocate, sets.data()),
                            "vkAllocateDescriptorSets for sampled mesh failed");
}

Result<void> VulkanMeshSamples::bind(VkDevice device, std::span<const VulkanMeshTarget> targets,
    std::span<const MeshPass::Handle> requests, const VulkanFilterFrame& filters, const VulkanComputeFrame& computes) {
  // The graphics fence precedes preparation. Refresh even on geometry hits:
  // an intervening aborted frame could have recycled the producer's image.
  std::array<VkDescriptorImageInfo, capacity> views{};
  std::array<VkWriteDescriptorSet, capacity> writes{};
  std::uint32_t count = 0;
  for (std::size_t i = 0; i < requests.size(); ++i) {
    const auto& mesh = requests[i];
    const auto found = std::ranges::find(targets, mesh, &VulkanMeshTarget::scheduled);
    if (found == targets.end())
      return std::unexpected(vulkan_error(ErrorCode::renderer_initialization_failed, "missing mesh graph target"));
    order[i] = static_cast<std::size_t>(found - targets.begin());
    if (!mesh->sampled()) continue;
    const auto view = upstream(*mesh, targets, std::span{order}.first(i), filters, computes);
    if (!view)
      return std::unexpected(vulkan_error(ErrorCode::renderer_initialization_failed, "missing mesh graph input"));
    // Each producer's final layout and external color-write -> fragment-read
    // dependency cover this Load, including arbitrary cross-texel reads.
    views[i] = {.imageView = view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    writes[count++] = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = sets[i], .dstBinding = 0,
        .descriptorCount = 1, .descriptorType = sampled, .pImageInfo = &views[i]};
  }
  vkUpdateDescriptorSets(device, count, writes.data(), 0, nullptr);
  return {};
}

void VulkanMeshSamples::release(VkDevice device) {
  if (pool) vkDestroyDescriptorPool(device, pool, nullptr);
  if (layout) vkDestroyPipelineLayout(device, layout, nullptr);
  if (images) vkDestroyDescriptorSetLayout(device, images, nullptr);
  *this = {};
}

} // namespace cgpui
