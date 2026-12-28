#pragma once

#include "metal_native_internal.hpp"

namespace cgpui {

Result<void> metal_prepare_external_images(id<MTLDevice> device, const MetalNativeTargets& committed,
                                           std::span<const NativePass::Handle> requests,
                                           detail::MetalExternalBatch& batch);
void metal_record_external_image(id<MTLCommandBuffer> buffer, const MetalExternalImage& image);

// Covers every return from present(), including a failed encoder or capture.
// Published targets have moved out and committed candidates are already empty.
struct MetalNativeCleanup {
  MetalNativeCache& cache;
  MetalNativeTargets& targets;
  ~MetalNativeCleanup();
};

} // namespace cgpui
