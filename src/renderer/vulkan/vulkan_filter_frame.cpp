#include "vulkan_filter_frame_internal.hpp"
#include "../planning/filter_slots_internal.hpp"

#include "vulkan_image_texture_descriptors_internal.hpp"
#include "vulkan_pass_plan_internal.hpp"

namespace cgpui {
namespace {
bool fits(const ImageFilter& filter, const VkPhysicalDeviceLimits& limits) {
  return filter.width <= limits.maxImageDimension2D && filter.height <= limits.maxImageDimension2D &&
         filter.width <= limits.maxFramebufferWidth && filter.height <= limits.maxFramebufferHeight &&
         filter.width <= limits.maxViewportDimensions[0] && filter.height <= limits.maxViewportDimensions[1];
}
} // namespace

Result<void> VulkanPassPlan::add(const ImageFilter::Handle& filter, const VkPhysicalDeviceLimits& limits) {
  if (std::ranges::contains(filters.visible(), filter)) return {};
  if (!fits(*filter, limits))
    return std::unexpected(vulkan_error(ErrorCode::invalid_argument, "Vulkan filter exceeds device limits"));
  filters.pixels += std::uint64_t(filter->width) * filter->height;
  if (filters.count == filters.slots.size() || filters.pixels > detail::max_filter_pixels)
    return std::unexpected(vulkan_error(ErrorCode::invalid_argument, "Vulkan filter target budget exceeded"));
  filters.slots[filters.count++] = filter;
  return {};
}

Result<void> VulkanFilterFrame::prepare(VkPhysicalDevice physical, VkDevice device,
                                        std::span<ImageFilter::Handle> requests) {
  const auto count = requests.size();
  if (!count) {
    release(device);
    return {};
  }
  if (!pipeline) {
    if (auto ok = create_pipeline(physical, device, *requests.front()); !ok) {
      release(device);
      return ok;
    }
    targets.reserve(detail::max_frame_filters);
  }
  // Retire unused sizes before allocating any new ones, including on shrink.
  // Slot reuse depends on extent; source reuse additionally requires identity.
  if (targets.size() < count) targets.resize(count);
  detail::order_filter_slots(targets, requests, [](const VulkanFilterTarget& target) {
    const auto size = target.source.extent;
    return detail::FilterSlotView{size.width, size.height, target.uploaded};
  });
  for (std::size_t i = 0; i < targets.size(); ++i) {
    auto& target = targets[i];
    const auto size = target.source.extent;
    if (i >= count || size.width != requests[i]->width || size.height != requests[i]->height)
      target.release(device);
  }
  targets.resize(count);
  for (std::size_t i = 0; i < count; ++i) {
    auto& target = targets[i];
    target.scheduled = std::move(requests[i]);
    if (auto ok = target.prepare(physical, device, pass, descriptors); !ok) {
      release(device);
      return ok;
    }
  }
  return {};
}

const VulkanImageTextureResource* VulkanFilterFrame::texture(const ImageDraw& draw) const {
  for (const auto& target : targets)
    if (target.scheduled == draw.filter) return &target.output;
  return nullptr;
}

void VulkanFilterFrame::commit() {
  for (auto& target : targets) {
    target.source.layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    target.uploaded = target.scheduled;
    detail::FilterSubmission::record_render(*target.scheduled);
    target.scheduled.reset();
  }
}

void VulkanFilterFrame::release(VkDevice device) {
  for (auto& target : targets) target.release(device);
  targets.clear();
  if (pipeline) vkDestroyPipeline(device, pipeline, nullptr);
  if (layout) vkDestroyPipelineLayout(device, layout, nullptr);
  if (pass) vkDestroyRenderPass(device, pass, nullptr);
  pipeline = VK_NULL_HANDLE;
  layout = VK_NULL_HANDLE;
  pass = VK_NULL_HANDLE;
  vulkan_destroy_image_texture_descriptor_resources(device, descriptors);
}
} // namespace cgpui
