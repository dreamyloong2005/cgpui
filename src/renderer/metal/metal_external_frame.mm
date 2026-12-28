#include "metal_external_internal.hpp"

namespace cgpui {
namespace {

// No views, buffer-backed aliases, heaps or untracked resources. The trusted
// provider owns the standalone texture; the renderer never recycles it.
bool sampleable(id<MTLDevice> device, id<MTLTexture> texture, const NativePass& pass) {
  return texture.device == device && texture.textureType == MTLTextureType2D &&
         texture.width == pass.width && texture.height == pass.height && texture.depth == 1 &&
         texture.mipmapLevelCount == 1 && texture.arrayLength == 1 && texture.sampleCount == 1 &&
         texture.pixelFormat == MTLPixelFormatRGBA8Unorm && (texture.usage & MTLTextureUsageShaderRead) &&
         (texture.storageMode == MTLStorageModePrivate || texture.storageMode == MTLStorageModeShared) &&
         texture.hazardTrackingMode != MTLHazardTrackingModeUntracked && !texture.framebufferOnly &&
         !texture.parentTexture && !texture.buffer && !texture.heap && !texture.iosurface;
}

std::uint64_t counter(void* handle) noexcept {
  id<MTLSharedEvent> event = (__bridge id<MTLSharedEvent>)handle;
  return event.signaledValue;
}

} // namespace

Result<void> metal_prepare_external_images(id<MTLDevice> device, const MetalNativeTargets& committed,
                                           std::span<const NativePass::Handle> requests,
                                           detail::MetalExternalBatch& batch) {
  if (auto ok = batch.collect((__bridge void*)device, requests); !ok) return ok;
  for (std::size_t i = 0; i < requests.size(); ++i) {
    const auto& image = batch.imports[i];
    if (!image || !image->texture) continue;
    id<MTLTexture> texture = (__bridge id<MTLTexture>)image->texture;
    if (!sampleable(device, texture, *requests[i]))
      return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid Metal external image device or texture"});
    for (const auto& slot : committed)
      if (slot.output == texture)
        return std::unexpected(Error{ErrorCode::invalid_argument, "Metal external image aliases an inline target"});
    if (image->event) {
      // MTLEvent.device is nullable for shared events. Texture ownership
      // always has to match, even when the event has no device affinity.
      id<MTLSharedEvent> event = (__bridge id<MTLSharedEvent>)image->event;
      if (![event conformsToProtocol:@protocol(MTLSharedEvent)] || (event.device && event.device != device))
        return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid Metal external image shared event"});
    }
  }
  return batch.poll(counter);
}

void metal_record_external_image(id<MTLCommandBuffer> buffer, const MetalExternalImage& image) {
  // Only already-reached values survive poll(). Establish GPU visibility
  // across queues, never make the UI depend on a future publication.
  if (image.event) {
    id<MTLSharedEvent> event = (__bridge id<MTLSharedEvent>)image.event;
    [buffer encodeWaitForEvent:event value:image.value];
  } else if (image.status == ExternalImageStatus::record) {
    image.produce((__bridge void*)buffer, image.lease.get());
  }
}

MetalNativeCleanup::~MetalNativeCleanup() {
  targets.clear();
  if (cache.owner) cache.owner->discard();
}

} // namespace cgpui
