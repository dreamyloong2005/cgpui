#include "metal_filter_internal.hpp"
#include "../filter_image_observer_internal.hpp"
#include "cgpui/renderer/image_filter.hpp"

#include <cstring>

namespace cgpui {
namespace {

id<MTLTexture> allocate(id<MTLDevice> device, const ImageFilter& filter, detail::FilterImage role) {
  MTLTextureDescriptor* descriptor = [MTLTextureDescriptor
      texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                  width:filter.width height:filter.height mipmapped:NO];
  descriptor.storageMode = MTLStorageModePrivate;
  descriptor.usage = MTLTextureUsageShaderRead;
  if (role != detail::FilterImage::source) descriptor.usage |= MTLTextureUsageRenderTarget;
  id<MTLTexture> texture = [device newTextureWithDescriptor:descriptor];
  if (auto* observer = detail::FilterImageObserver::current; observer && texture != nil)
    observer->native_texture(role, (__bridge void*)texture);
  return texture;
}

// A previous frame can still sample this slot. Only write from the ordered
// command queue, never replaceRegion on a shared texture from the CPU.
Result<void> upload(id<MTLCommandBuffer> buffer, MetalFilterTarget& target, const ImageFilter& filter) {
  const NSUInteger row = filter.width * 4U;
  const NSUInteger stride = (row + 255U) & ~NSUInteger{255};
  const NSUInteger size = stride * filter.height;
  id<MTLBuffer> staging = [buffer.device newBufferWithLength:size options:MTLResourceStorageModeShared];
  if (staging == nil)
    return std::unexpected(Error{ErrorCode::renderer_initialization_failed, "Metal filter staging allocation failed"});
  auto* data = static_cast<std::uint8_t*>(staging.contents);
  for (NSUInteger y = 0; y < filter.height; ++y)
    std::memcpy(data + y * stride, filter.rgba.data() + y * row, row);
  if (auto* observer = detail::FilterImageObserver::current) observer->input_staged(filter.rgba.size());

  id<MTLBlitCommandEncoder> encoder = [buffer blitCommandEncoder];
  if (encoder == nil)
    return std::unexpected(Error{ErrorCode::frame_acquisition_failed, "Metal filter upload encoder creation failed"});
  [encoder copyFromBuffer:staging sourceOffset:0 sourceBytesPerRow:stride sourceBytesPerImage:size
               sourceSize:MTLSizeMake(filter.width, filter.height, 1)
                toTexture:target.source destinationSlice:0 destinationLevel:0
        destinationOrigin:MTLOriginMake(0, 0, 0)];
  [encoder endEncoding];

  // A failed or still-pending upload must not make the next frame skip
  // staging. Keep completion separate from the lifetime of the cache slot.
  auto ready = std::make_shared<std::atomic_bool>(false);
  target.uploaded = ready;
  [buffer addCompletedHandler:^(id<MTLCommandBuffer> completed) {
    ready->store(completed.status == MTLCommandBufferStatusCompleted);
  }];
  return {};
}

} // namespace

Result<void> metal_prepare_filter_target(id<MTLCommandBuffer> buffer, MetalFilterTarget& target,
                                         const ImageFilter& filter) {
  if (!target.width) {
    target.source = allocate(buffer.device, filter, detail::FilterImage::source);
    target.scratch = allocate(buffer.device, filter, detail::FilterImage::scratch);
    target.output = allocate(buffer.device, filter, detail::FilterImage::output);
    if (target.source == nil || target.scratch == nil || target.output == nil)
      return std::unexpected(Error{ErrorCode::renderer_initialization_failed, "Metal filter texture allocation failed"});
    target.width = filter.width;
    target.height = filter.height;
  }
  if (target.uploaded && target.uploaded->load()) return {};
  return upload(buffer, target, filter);
}

} // namespace cgpui
