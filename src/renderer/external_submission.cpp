#include "native_state_internal.hpp"

#include <type_traits>

namespace cgpui::detail {
namespace {
auto invalid(const char* message) {
  return std::unexpected(Error{ErrorCode::invalid_argument, message});
}

template<class Image>
bool valid_payload(const Image& image, bool resource, bool empty, bool native) {
  using enum ExternalImageStatus;
  const bool owns = resource && image.lease && image.lease.use_count() > 0;
  if (native || image.value)
    return image.status == ready && owns && !image.produce && !image.completed &&
           !image.completed.use_count() && native && image.value && image.value != UINT64_MAX;
  switch (image.status) {
    case pending:
    case closed:
      return empty && !image.lease && !image.lease.use_count() && !image.produce &&
             !image.completed && !image.completed.use_count();
    case record:
      return owns && image.produce && !image.completed && !image.completed.use_count();
    case ready:
      return owns && !image.produce && image.completed && image.completed.use_count() > 0;
  }
  return false;
}

template<class Provider, class Request>
auto acquire_image(const NativePass& pass, const auto& state, Request request) noexcept {
  using Image = std::invoke_result_t<Provider, const Request&, void*>;
  const auto provider = std::get_if<Provider>(&state.recorder);
  const auto device = state.device.lock();
  request.cache = provider && device ? device->slot(pass) : nullptr;
  if (!request.cache) return Image{.status = ExternalImageStatus::closed};
  return (*provider)(request, state.payload.get());
}

bool waiting_for_signal(const auto& image) noexcept {
  return image.status == ExternalImageStatus::ready && image.completed && !image.completed->load(std::memory_order_acquire);
}
} // namespace

bool ExternalSubmission::external(const NativePass& pass) noexcept {
  const auto& fn = pass.state_->recorder;
  return std::holds_alternative<Dx12ImageProvider>(fn) || std::holds_alternative<VulkanImageProvider>(fn) ||
         std::holds_alternative<MetalImageProvider>(fn);
}

Dx12ExternalImage ExternalSubmission::acquire(const NativePass& pass, const Dx12ImageRequest& request) noexcept {
  return acquire_image<Dx12ImageProvider>(pass, *pass.state_, request);
}

MetalExternalImage ExternalSubmission::acquire(const NativePass& pass, const MetalImageRequest& request) noexcept {
  return acquire_image<MetalImageProvider>(pass, *pass.state_, request);
}

VulkanExternalImage ExternalSubmission::acquire(const NativePass& pass, const VulkanImageRequest& request) noexcept {
  return acquire_image<VulkanImageProvider>(pass, *pass.state_, request);
}

Result<void> ExternalSubmission::validate(const Dx12ExternalImage& image) {
  if (!valid_payload(image, image.texture != nullptr, !image.texture, image.fence != nullptr))
    return invalid("DX12 external image requires an owned texture and exactly one synchronization mode");
  return {};
}

Result<void> ExternalSubmission::validate(const MetalExternalImage& image) {
  if (!valid_payload(image, image.texture != nullptr, !image.texture, image.event != nullptr))
    return invalid("Metal external image requires an owned texture and exactly one synchronization mode");
  return {};
}

Result<void> ExternalSubmission::validate(const VulkanExternalImage& image, const VulkanImageRequest& request) {
  // VkImage is opaque; validate the trusted provider's declaration before
  // creating a view. VK_FORMAT_R8G8B8A8_UNORM is 37 in the Vulkan registry.
  constexpr std::uint32_t rgba8 = 37;
  const bool empty = !image.device && !image.image && !image.width && !image.height && !image.format;
  const bool matches = image.image && image.device && image.device == request.device &&
      image.width == request.width && image.height == request.height && image.format == rgba8;
  if ((image.timeline && request.producer_family == UINT32_MAX) ||
      !valid_payload(image, matches, empty, image.timeline != 0))
    return invalid("Vulkan external image requires matching device, extent, RGBA8, lease and synchronization");
  return {};
}

bool ExternalSubmission::waiting(const Dx12ExternalImage& image) noexcept { return waiting_for_signal(image); }
bool ExternalSubmission::waiting(const MetalExternalImage& image) noexcept { return waiting_for_signal(image); }
bool ExternalSubmission::waiting(const VulkanExternalImage& image) noexcept { return waiting_for_signal(image); }

} // namespace cgpui::detail
