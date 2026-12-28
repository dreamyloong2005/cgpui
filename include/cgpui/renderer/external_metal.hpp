#pragma once

#include "cgpui/renderer/external_image.hpp"

namespace cgpui {

struct MetalImageRequest {
  // Borrowed __bridge device and per-pass slot, valid only during acquire.
  void* device = nullptr;
  std::uint32_t width = 0, height = 0;
  std::shared_ptr<void>* cache = nullptr;
};

// The lease owns the same-device, shader-readable, single-mip/sample RGBA8
// UNORM 2D texture and producer resources until release, possibly on a
// completion thread. Use __bridge pointers. Do not overwrite a leased result.
struct MetalExternalImage {
  ExternalImageStatus status = ExternalImageStatus::pending;
  void* texture = nullptr;
  std::shared_ptr<void> lease;
  // Record into the borrowed command buffer, outside a render pass. End
  // your own encoders; never retain, enqueue, commit or wait on the buffer.
  void (*produce)(void* command_buffer, void* lease) noexcept = nullptr;
  ExternalImageCompletion completed;
  // Instead of completed, lease a same-device MTLSharedEvent. Signal on
  // the writing GPU queue monotonically after all writes. Reserve 0 and UINT64_MAX.
  void* event = nullptr;
  std::uint64_t value = 0;
};

using MetalImageProvider = MetalExternalImage (*)(const MetalImageRequest&, void*) noexcept;
[[nodiscard]] Result<NativePass::Handle> make_metal_external_image(
    ExternalImageDescriptor desc, std::shared_ptr<void> state, MetalImageProvider acquire);

} // namespace cgpui
