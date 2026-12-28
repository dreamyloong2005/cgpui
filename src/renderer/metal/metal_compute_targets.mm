#include "metal_compute_internal.hpp"
#include "metal_depth_internal.hpp"
#include "../compute_resource_observer_internal.hpp"

namespace cgpui {
namespace {
using detail::ComputeResource;
using detail::ComputeResourceObserver;

void observe(ComputeResource role, id<MTLResource> resource) {
  if (auto* observer = ComputeResourceObserver::current; observer && resource != nil)
    observer->native_texture(role, (__bridge void*)resource);
}

Result<void> allocate(id<MTLDevice> device, MetalComputeTarget& target, const ComputePass& job) {
  target.input = [device newBufferWithLength:job.input.size() * sizeof(std::uint32_t)
                                     options:MTLResourceStorageModePrivate];
  target.sums = [device newBufferWithLength:job.output_count * sizeof(std::uint32_t)
                                    options:MTLResourceStorageModePrivate];
  target.output = metal_depth_attachment(device, job.width, job.height, MTLPixelFormatRGBA8Unorm);
  observe(ComputeResource::input, target.input);
  observe(ComputeResource::sums, target.sums);
  observe(ComputeResource::output, target.output);
  if (target.input == nil || target.sums == nil || target.output == nil)
    return std::unexpected(Error{ErrorCode::renderer_initialization_failed, "Metal compute allocation failed"});
  target.width = job.width;
  target.height = job.height;
  target.input_count = static_cast<std::uint32_t>(job.input.size());
  target.output_count = job.output_count;
  return {};
}
} // namespace

Result<void> metal_prepare_compute_target(id<MTLCommandBuffer> buffer, MetalComputeTarget& target,
                                         const ComputePass& job) {
  if (!target.width) {
    if (auto ok = allocate(buffer.device, target, job); !ok) return ok;
  }
  // Never overwrite an in-flight input from the host. The blit, dispatch,
  // resolve and UI encoders use tracked resources on the same ordered queue.
  id<MTLBuffer> staging = nil;
  if (!target.uploaded || !target.uploaded->load()) {
    staging = [buffer.device newBufferWithBytes:job.input.data() length:target.input.length
                                       options:MTLResourceStorageModeShared];
    if (staging == nil)
      return std::unexpected(Error{ErrorCode::renderer_initialization_failed, "Metal compute input staging failed"});
    if (auto* observer = ComputeResourceObserver::current) observer->input_uploaded(target.input.length);
  }
  id<MTLBlitCommandEncoder> blit = [buffer blitCommandEncoder];
  if (blit == nil)
    return std::unexpected(Error{ErrorCode::frame_acquisition_failed, "Metal compute blit encoder creation failed"});
  if (staging != nil) {
    [blit copyFromBuffer:staging sourceOffset:0 toBuffer:target.input destinationOffset:0 size:target.input.length];
    // A late completion must never bless a replacement input, even if the
    // same slot and buffer are reused before the callback runs.
    auto ready = std::make_shared<std::atomic_bool>(false);
    target.uploaded = ready;
    [buffer addCompletedHandler:^(id<MTLCommandBuffer> completed) {
      ready->store(completed.status == MTLCommandBufferStatusCompleted);
    }];
  }
  [blit fillBuffer:target.sums range:NSMakeRange(0, target.sums.length) value:0];
  [blit endEncoding];
  return {};
}

} // namespace cgpui
