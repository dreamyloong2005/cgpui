#include "metal_depth_internal.hpp"

namespace cgpui {

id<MTLTexture> metal_depth_attachment(id<MTLDevice> device, NSUInteger width, NSUInteger height,
                                      MTLPixelFormat format) {
  MTLTextureDescriptor* descriptor = [MTLTextureDescriptor
      texture2DDescriptorWithPixelFormat:format width:width height:height mipmapped:NO];
  descriptor.storageMode = MTLStorageModePrivate;
  descriptor.usage = MTLTextureUsageRenderTarget;
  if (format == MTLPixelFormatRGBA8Unorm) descriptor.usage |= MTLTextureUsageShaderRead;
  return [device newTextureWithDescriptor:descriptor];
}

MTLRenderPassDescriptor* metal_depth_pass(id<MTLTexture> color, id<MTLTexture> depth, Color clear) {
  MTLRenderPassDescriptor* pass = [MTLRenderPassDescriptor renderPassDescriptor];
  pass.colorAttachments[0].texture = color;
  pass.colorAttachments[0].loadAction = MTLLoadActionClear;
  pass.colorAttachments[0].storeAction = MTLStoreActionStore;
  pass.colorAttachments[0].clearColor = MTLClearColorMake(clear.r, clear.g, clear.b, clear.a);
  pass.depthAttachment.texture = depth;
  pass.depthAttachment.loadAction = MTLLoadActionClear;
  pass.depthAttachment.storeAction = MTLStoreActionDontCare;
  pass.depthAttachment.clearDepth = 1.0;
  return pass;
}

} // namespace cgpui
