#include "../external_image/provider.hpp"

#import <Metal/Metal.h>

#include <cstring>

namespace lab::external {
namespace {

struct Lease {
  std::shared_ptr<Counts> counts;
  __strong id<MTLTexture> texture = nil;
  __strong id<MTLBuffer> staging = nil;
  NSUInteger pitch = 0;
  ~Lease() { if (counts) ++counts->retired; }
};

bool prepare(id<MTLDevice> device, const Frame& frame, Fault fault, Lease& lease) {
  const auto stride = std::size_t(frame.width) * 4;
  if (!frame.width || !frame.height || frame.pixels.size() != stride * frame.height) return false;
  const auto format = fault == Fault::format ? MTLPixelFormatBGRA8Unorm : MTLPixelFormatRGBA8Unorm;
  auto* desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format
      width:frame.width height:frame.height mipmapped:NO];
  desc.storageMode = MTLStorageModePrivate;
  desc.usage = MTLTextureUsageShaderRead;
  desc.hazardTrackingMode = MTLHazardTrackingModeTracked;
  lease.texture = [device newTextureWithDescriptor:desc];
  lease.pitch = (stride + 255) / 256 * 256;
  lease.staging = [device newBufferWithLength:lease.pitch * frame.height options:MTLResourceStorageModeShared];
  auto* dest = static_cast<std::uint8_t*>(lease.staging.contents);
  if (!lease.texture || !dest) return false;
  for (std::size_t y = 0; y < frame.height; ++y)
    std::memcpy(dest + y * lease.pitch, frame.pixels.data() + y * stride, stride);
  return true;
}

void produce(void* command_buffer, void* payload) noexcept {
  auto& lease = *static_cast<Lease*>(payload);
  __unsafe_unretained id<MTLCommandBuffer> commands = (__bridge id<MTLCommandBuffer>)command_buffer;
  id<MTLBlitCommandEncoder> blit = [commands blitCommandEncoder];
  if (!blit) {
    ++lease.counts->errors;
    return;
  }
  [blit copyFromBuffer:lease.staging sourceOffset:0 sourceBytesPerRow:lease.pitch
      sourceBytesPerImage:lease.pitch * lease.texture.height
      sourceSize:MTLSizeMake(lease.texture.width, lease.texture.height, 1)
      toTexture:lease.texture destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0, 0, 0)];
  [blit endEncoding];
  ++lease.counts->recorded;
}
} // namespace

cgpui::MetalExternalImage acquire_metal(const cgpui::MetalImageRequest& request, void* data) noexcept {
  using namespace cgpui;
  auto& source = *static_cast<Source*>(data);
  try {
    const auto packet = source.poll();
    if (packet.status == ExternalImageStatus::pending || packet.status == ExternalImageStatus::closed)
      return {.status = packet.status};
    auto lease = std::make_shared<Lease>();
    id<MTLDevice> device = (__bridge id<MTLDevice>)request.device;
    auto& id_seen = source.counts->registry_id;
    if (device && device.registryID && (!id_seen || id_seen == device.registryID) &&
        packet.frame && prepare(device, *packet.frame, packet.fault, *lease)) {
      id_seen = device.registryID;
      lease->counts = source.counts;
      ++lease->counts->created;
      return {.status = ExternalImageStatus::record, .texture = (__bridge void*)lease->texture,
              .lease = lease, .produce = produce};
    }
  } catch (...) {
    // Never throw across the provider boundary.
  }
  ++source.counts->errors;
  return {.status = ExternalImageStatus::closed};
}

} // namespace lab::external
