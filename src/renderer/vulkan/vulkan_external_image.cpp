#include "vulkan_native_frame_internal.hpp"
#include "vulkan_image_texture_descriptors_internal.hpp"

#include <bit>

namespace cgpui {

Result<void> vulkan_acquire_external_images(VkPhysicalDevice physical, VkDevice device,
    std::span<const NativePass::Handle> requests, std::span<VulkanExternalImage> images,
    const VulkanProducer& producer, VkResult& failure) {
  // Acquire once per visible identity. No views or commands until the entire
  // batch is accepted. A repeated image from separate providers could alias
  // two writers or replace another draw's contents before the UI samples it.
  for (std::size_t i = 0; i < requests.size(); ++i) {
    const auto& job = *requests[i];
    if (!detail::ExternalSubmission::external(job)) continue;
    const VulkanImageRequest request{
        .physical = physical, .device = device, .width = job.width, .height = job.height,
        .producer_family = producer.family};
    auto image = detail::ExternalSubmission::acquire(job, request);
    if (auto ok = detail::ExternalSubmission::validate(image, request); !ok) return ok;
    if (image.status == ExternalImageStatus::pending || image.status == ExternalImageStatus::closed) continue;
    for (const auto& prior : images.first(i))
      if (prior.image == image.image)
        return std::unexpected(vulkan_error(ErrorCode::invalid_argument, "Duplicate Vulkan external image"));
    images[i] = std::move(image);
  }
  // Keep even unfinished publications during alias checks: a second
  // provider may otherwise record a write into a still-busy image.
  for (auto& image : images.first(requests.size())) {
    if (detail::ExternalSubmission::waiting(image)) image = {};
    if (!image.timeline) continue;
    // Never enqueue a future wait: a producer may be gated on the host.
    std::uint64_t reached{};
    failure = producer.counter(device, std::bit_cast<VkSemaphore>(image.timeline), &reached);
    if (failure != VK_SUCCESS) return require_vk_success(failure, "Vulkan producer counter query failed");
    if (reached < image.value) image = {};
  }
  return {};
}

Result<void> VulkanNativeTarget::import_view(VkDevice device, const VulkanImageTextureResources& descriptors) {
  // Never put a borrowed VkImage or its memory into the owning texture
  // resource. Only the view and descriptors are created and freed here.
  output.extent = {external.width, external.height};
  output.format = VK_FORMAT_R8G8B8A8_UNORM;
  output.layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
  const auto info = vulkan_image_texture_view_create_info(std::bit_cast<VkImage>(external.image), output.format);
  VkImageView view = VK_NULL_HANDLE;
  const auto created = vkCreateImageView(device, &info, nullptr, &view);
  if (created != VK_SUCCESS) return require_vk_success(created, "vkCreateImageView for external image failed");
  output.image_view = view;
  return vulkan_bind_image_texture_resource_descriptors(device, descriptors, output);
}

void VulkanNativeTarget::discard_unsubmitted() {
  // commit() moves scheduled into in_flight only after successful submit.
  // A rejected import must not keep the producer's lease until a retry.
  if (!scheduled) return;
  if (external.image) release(external.device);
  else scheduled.reset();
}

} // namespace cgpui
