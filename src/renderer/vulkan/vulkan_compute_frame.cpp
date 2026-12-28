#include "vulkan_compute_frame_internal.hpp"

#include "vulkan_compute_limits_internal.hpp"
#include "vulkan_fullscreen_pipeline_internal.hpp"
#include "vulkan_image_texture_descriptors_internal.hpp"
#include "vulkan_pass_plan_internal.hpp"

namespace cgpui {

Result<void> VulkanComputeFrame::create(VkPhysicalDevice physical, VkDevice device, std::uint32_t family) {
  std::uint32_t count = 0;
  vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, nullptr);
  std::vector<VkQueueFamilyProperties> families(count);
  vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, families.data());
  if (!vulkan_compute_queue_supported(families, family))
    return std::unexpected(vulkan_error(ErrorCode::unsupported_platform,
        "Vulkan compute queue required on the selected graphics family"));
  if (auto ok = vulkan_create_fullscreen_pass(physical, device, false, pass); !ok) return ok;
  if (auto ok = create_storage_layout(device); !ok) return ok;
  return vulkan_create_image_texture_descriptor_resources(device, descriptors);
}

Result<void> VulkanPassPlan::add(const ComputePass::Handle& job, const VkPhysicalDeviceLimits& limits) {
  if (std::ranges::contains(computes.visible(), job)) return {};
  if (job->program->spirv_compute().empty())
    return std::unexpected(vulkan_error(ErrorCode::unsupported_platform, "Missing Vulkan compute target"));
  if (!vulkan_compute_fits(*job, limits))
    return std::unexpected(vulkan_error(ErrorCode::unsupported_platform, "Vulkan compute exceeds device limits"));
  computes.pixels += std::uint64_t(job->width) * job->height;
  inputs += job->input.size();
  if (computes.count == computes.slots.size() || computes.pixels > detail::max_compute_pixels ||
      inputs > detail::max_compute_inputs)
    return std::unexpected(vulkan_error(ErrorCode::invalid_argument, "Vulkan compute target budget exceeded"));
  computes.slots[computes.count++] = job;
  return {};
}

Result<void> VulkanComputeFrame::prepare(VkPhysicalDevice physical, VkDevice device, std::uint32_t family,
                                         std::span<ComputePass::Handle> requested) {
  if (requested.empty()) {
    release(device);
    return {};
  }
  if (!pass) {
    if (auto ok = create(physical, device, family); !ok) {
      release(device);
      return ok;
    }
    targets.reserve(detail::max_frame_computes);
    pipelines.reserve(detail::max_frame_computes);
  }
  // Match by input identity before offering exact-size storage to a
  // different job. Programs do not own buffers or color attachments.
  for (auto& target : targets) target.scheduled.reset();
  for (const bool exact : {true, false}) {
    for (auto& job : requested) {
      if (!job) continue;
      for (auto& target : targets) {
        if (target.scheduled || !target.matches(*job)) continue;
        if (exact && target.uploaded.lock() != job) continue;
        target.scheduled = std::move(job);
        break;
      }
    }
  }
  for (auto& target : targets)
    if (!target.scheduled) target.release(device, storage_pool);
  std::erase_if(targets, [](const auto& target) { return !target.scheduled; });
  for (auto& job : requested)
    if (job) targets.emplace_back().scheduled = std::move(job);
  if (auto ok = prepare_pipelines(device); !ok) {
    release(device);
    return ok;
  }
  for (auto& target : targets) {
    if (auto ok = target.prepare(physical, device, *this); !ok) {
      release(device);
      return ok;
    }
  }
  return {};
}

const VulkanImageTextureResource* VulkanComputeFrame::texture(const ImageDraw& draw) const {
  for (const auto& target : targets)
    if (target.scheduled == draw.compute) return &target.output;
  return nullptr;
}

void VulkanComputeFrame::commit() {
  for (auto& target : targets) {
    detail::ComputeSubmission::record_dispatch(*target.scheduled);
    target.uploaded = target.scheduled;
    target.scheduled.reset();
  }
}

void VulkanComputeFrame::release(VkDevice device) {
  for (auto& target : targets) target.release(device, storage_pool);
  targets.clear();
  for (auto& p : pipelines) p.release(device);
  pipelines.clear();
  if (storage_pool) vkDestroyDescriptorPool(device, storage_pool, nullptr);
  if (layout) vkDestroyPipelineLayout(device, layout, nullptr);
  if (storage_layout) vkDestroyDescriptorSetLayout(device, storage_layout, nullptr);
  if (pass) vkDestroyRenderPass(device, pass, nullptr);
  vulkan_destroy_image_texture_descriptor_resources(device, descriptors);
  storage_pool = VK_NULL_HANDLE;
  storage_layout = VK_NULL_HANDLE;
  pass = VK_NULL_HANDLE;
  layout = VK_NULL_HANDLE;
}

} // namespace cgpui
