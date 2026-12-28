#pragma once

#include "provider.hpp"

namespace lab::external {

// Test provider only. A watchdog can release the GPU gate from another
// thread even if submission or frame admission unexpectedly blocks.
struct Writer {
  virtual ~Writer() = default;
  virtual bool submit() noexcept = 0;
  virtual bool pending() const noexcept = 0;
  virtual bool unblock() noexcept = 0;
  virtual bool finish() noexcept = 0;
};

#ifdef _WIN32
std::shared_ptr<Writer> queue_dx12(const cgpui::Dx12ImageRequest&, Source&, cgpui::Dx12ExternalImage&,
                                   bool fresh = false, unsigned ordinal = 0) noexcept;
#endif
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
std::shared_ptr<Writer> queue_vulkan(const cgpui::VulkanImageRequest&, Source&, cgpui::VulkanExternalImage&) noexcept;
#endif
#if defined(CGPUI_EXTERNAL_METAL_PROBE)
std::shared_ptr<Writer> queue_metal(const cgpui::MetalImageRequest&, Source&, cgpui::MetalExternalImage&) noexcept;
#endif

} // namespace lab::external
