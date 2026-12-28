#pragma once

#include "cgpui/renderer/external_dx12.hpp"
#include "cgpui/renderer/external_metal.hpp"
#include "cgpui/renderer/external_vulkan.hpp"

namespace cgpui::detail {

struct ExternalSubmission {
  static bool external(const NativePass& pass) noexcept;
  static Dx12ExternalImage acquire(const NativePass& pass, const Dx12ImageRequest& request) noexcept;
  static MetalExternalImage acquire(const NativePass& pass, const MetalImageRequest& request) noexcept;
  static VulkanExternalImage acquire(const NativePass& pass, const VulkanImageRequest& request) noexcept;
  static Result<void> validate(const Dx12ExternalImage& image);
  static Result<void> validate(const MetalExternalImage& image);
  static Result<void> validate(const VulkanExternalImage& image, const VulkanImageRequest& request);
  static bool waiting(const Dx12ExternalImage& image) noexcept;
  static bool waiting(const MetalExternalImage& image) noexcept;
  static bool waiting(const VulkanExternalImage& image) noexcept;
};

} // namespace cgpui::detail
