#include "vulkan_compute_frame_internal.hpp"

#include "../compute_submission_internal.hpp"
#include "vulkan_image_pipeline_resources_internal.hpp"

namespace cgpui {

Result<void> VulkanComputeFrame::create_storage_layout(VkDevice device) {
  constexpr auto storage = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
  constexpr VkDescriptorSetLayoutBinding bindings[]{
      {0, storage, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr},
      {1, storage, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr},
      {2, storage, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}};
  const VkDescriptorSetLayoutCreateInfo set{
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
      .bindingCount = 3, .pBindings = bindings};
  if (auto ok = require_vk_success(vkCreateDescriptorSetLayout(device, &set, nullptr, &storage_layout),
          "vkCreateDescriptorSetLayout for compute failed"); !ok) return ok;
  constexpr VkDescriptorPoolSize size{storage, 3 * detail::max_frame_computes};
  const VkDescriptorPoolCreateInfo pool{
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
      .flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT,
      .maxSets = detail::max_frame_computes, .poolSizeCount = 1, .pPoolSizes = &size};
  if (auto ok = require_vk_success(vkCreateDescriptorPool(device, &pool, nullptr, &storage_pool),
          "vkCreateDescriptorPool for compute failed"); !ok) return ok;
  constexpr VkPushConstantRange range{stages, 0, 32};
  const auto info = vulkan_image_pipeline_layout_create_info(storage_layout, range);
  return require_vk_success(vkCreatePipelineLayout(device, &info, nullptr, &layout),
                            "vkCreatePipelineLayout for compute failed");
}

Result<void> VulkanComputeTarget::bind_storage(VkDevice device, const VulkanComputeFrame& frame) {
  const VkDescriptorSetAllocateInfo allocate{.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
      .descriptorPool = frame.storage_pool, .descriptorSetCount = 1, .pSetLayouts = &frame.storage_layout};
  if (auto ok = require_vk_success(vkAllocateDescriptorSets(device, &allocate, &storage),
          "vkAllocateDescriptorSets for compute failed"); !ok) return ok;
  // Binding 1 is the compute accumulator. Binding 2 is the same allocation
  // exposed read-only to the fragment stage, after the write/read barrier.
  const VkDescriptorBufferInfo buffers[]{{input.buffer, 0, input.bytes},
      {sums.buffer, 0, sums.bytes}, {sums.buffer, 0, sums.bytes}};
  VkWriteDescriptorSet writes[3]{};
  for (std::uint32_t i = 0; i < 3; ++i) {
    writes[i] = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = storage, .dstBinding = i,
                 .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                 .pBufferInfo = &buffers[i]};
  }
  vkUpdateDescriptorSets(device, 3, writes, 0, nullptr);
  return {};
}

} // namespace cgpui
