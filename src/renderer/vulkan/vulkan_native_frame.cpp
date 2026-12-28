#include "vulkan_native_frame_internal.hpp"

#include "vulkan_fullscreen_pipeline_internal.hpp"
#include "vulkan_image_texture_descriptors_internal.hpp"
#include "vulkan_pass_plan_internal.hpp"

namespace cgpui {

Result<void> VulkanPassPlan::add(const NativePass::Handle& job, const VkPhysicalDeviceLimits& limits) {
  if (std::ranges::contains(native.visible(), job)) return {};
  if (job->width > limits.maxImageDimension2D || job->height > limits.maxImageDimension2D ||
      job->width > limits.maxFramebufferWidth || job->height > limits.maxFramebufferHeight ||
      job->width > limits.maxViewportDimensions[0] || job->height > limits.maxViewportDimensions[1])
    return std::unexpected(vulkan_error(ErrorCode::invalid_argument, "Vulkan native pass exceeds device limits"));
  native.pixels += std::uint64_t(job->width) * job->height;
  if (native.count == native.slots.size() || native.pixels > detail::max_native_pixels)
    return std::unexpected(vulkan_error(ErrorCode::invalid_argument, "Vulkan native target budget exceeded"));
  native.slots[native.count++] = job;
  return {};
}

Result<void> VulkanNativeFrame::prepare(VkPhysicalDevice physical, VkDevice device,
                                        std::span<const NativePass::Handle> requests, VkResult& failure) {
  // The single-frame fence has retired. Dropping a size or hiding all
  // draws may free storage; it must never allow a pass to change devices.
  for (auto& target : targets) {
    // The provider can recycle its image on the next poll. Retire the
    // previous view and lease first, while its owning pass is still pinned.
    if (target.external.image) target.release(device);
    else target.in_flight.reset();
  }
  if (requests.empty()) {
    retire_targets(device);
    return {};
  }
  if (closed)
    return std::unexpected(vulkan_error(ErrorCode::invalid_argument, "Vulkan native renderer is closed"));
  if (auto ok = detail::NativeSubmission::bind(requests, RendererBackend::vulkan, owner); !ok) return ok;
  std::array<VulkanExternalImage, detail::max_frame_native_passes> images{};
  if (auto ok = vulkan_acquire_external_images(physical, device, requests, images, producer, failure); !ok) return ok;
  if (!pass) {
    targets.reserve(detail::max_frame_native_passes);
    VkRenderPass created = VK_NULL_HANDLE;
    if (auto ok = vulkan_create_fullscreen_pass(physical, device, false, created); !ok) return ok;
    pass = created;
    if (auto ok = vulkan_create_image_texture_descriptor_resources(device, descriptors); !ok) {
      retire_targets(device);
      return ok;
    }
    borrowed = device;
  }
  // Reuse by extent, including on reordering. Free all unclaimed targets
  // before allocating any replacements to respect the pixel budget at peak.
  for (std::size_t i = 0; i < requests.size(); ++i) {
    if (images[i].image) continue;
    const auto& job = requests[i];
    for (auto& target : targets) {
      const auto extent = target.output.extent;
      if (target.scheduled || job->width != extent.width || job->height != extent.height) continue;
      target.scheduled = job;
      break;
    }
  }
  for (auto& target : targets)
    if (!target.scheduled) target.release(device);
  std::erase_if(targets, [](const auto& target) { return !target.scheduled; });
  // The callback order is the first visible draw order, not cache order.
  for (std::size_t i = 0; i < requests.size(); ++i) {
    auto it = std::ranges::find(targets, requests[i], &VulkanNativeTarget::scheduled);
    if (it == targets.end()) {
      auto& target = targets.emplace_back();
      target.scheduled = requests[i];
      target.external = std::move(images[i]);
      try {
        auto ok = target.external.image ? target.import_view(device, descriptors)
                                        : target.create(physical, device, pass, descriptors);
        if (!ok) {
          retire_targets(device);
          return ok;
        }
      } catch (...) {
        retire_targets(device);
        throw;
      }
      it = targets.end() - 1;
    }
    if (&*it != &targets[i]) std::swap(targets[i], *it);
  }
  return {};
}

const VulkanImageTextureResource* VulkanNativeFrame::texture(const ImageDraw& draw) const {
  for (const auto& target : targets)
    if (target.scheduled == draw.native_pass) return &target.output;
  return nullptr;
}

void VulkanNativeFrame::pin_in_flight() noexcept {
  // The application can drop its last reference immediately after submit.
  // Separate these pins from scheduled, which is cleared on every exit.
  for (auto& target : targets) target.in_flight = std::move(target.scheduled);
}

void VulkanNativeFrame::commit() noexcept {
  pin_in_flight();
  if (owner) owner->commit();
}

void VulkanNativeFrame::revoke_device() noexcept {
  // Drop cache candidates and revoke old handles even when the driver
  // cannot confirm retirement. In-flight images have independent leases.
  owner.reset();
}

void VulkanNativeFrame::discard_cache_update() noexcept {
  if (owner) owner->discard();
}

void VulkanNativeFrame::release(VkDevice device) {
  retire_targets(device);
  owner.reset();
  producer = {.requested = producer.requested};
}

void VulkanNativeFrame::close() noexcept {
  // An outstanding RenderFrame can outlive the facade. Revoke its right
  // to record now, but keep GPU pins until the usual fence or teardown.
  closed = true;
  owner.reset();
}

} // namespace cgpui
