#include "probe.hpp"
#include "cgpui/renderer/native_metal.hpp"

#import <Metal/Metal.h>

#include <cstdio>

namespace lab::native {
namespace {

// This trusted callback owns its own pipeline, never a borrowed encoder,
// texture or command stream. The payload may be released off the main thread.
struct MetalPattern final : Pattern {
  __strong id<MTLRenderPipelineState> pipeline = nil;
};

id<MTLRenderPipelineState> make_pipeline(id<MTLDevice> device) {
  constexpr auto source = R"(#include <metal_stdlib>
using namespace metal;
vertex float4 s6_vertex(uint i [[vertex_id]]) {
  return float4(i == 1 ? 3 : -1, i == 2 ? 3 : -1, 0, 1);
}
fragment float4 s6_fragment(constant float4& rgba [[buffer(0)]]) {
  return rgba;
}
)";
  NSError* error = nil;
  id<MTLLibrary> library = [device newLibraryWithSource:[NSString stringWithUTF8String:source]
                                                options:nil error:&error];
  MTLRenderPipelineDescriptor* desc = [[MTLRenderPipelineDescriptor alloc] init];
  desc.vertexFunction = [library newFunctionWithName:@"s6_vertex"];
  desc.fragmentFunction = [library newFunctionWithName:@"s6_fragment"];
  desc.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA8Unorm;
  id<MTLRenderPipelineState> pipeline = nil;
  if (desc.vertexFunction && desc.fragmentFunction)
    pipeline = [device newRenderPipelineStateWithDescriptor:desc error:&error];
  if (!pipeline) std::fprintf(stderr, "S6 Metal pipeline failed: %s\n",
                              error ? error.localizedDescription.UTF8String : "missing shader function");
  return pipeline;
}

void record_metal(const cgpui::MetalNativeContext& context, void* data) noexcept {
  auto& p = *static_cast<MetalPattern*>(data);
  ++p.calls;
  __unsafe_unretained id<MTLDevice> device = (__bridge id<MTLDevice>)context.device;
  __unsafe_unretained id<MTLRenderCommandEncoder> encoder = (__bridge id<MTLRenderCommandEncoder>)context.encoder;
  __unsafe_unretained id<MTLTexture> target = (__bridge id<MTLTexture>)context.target;
  if (!device || !device.registryID || (p.registry_id && p.registry_id != device.registryID) ||
      !encoder || !target || encoder.device != device || target.device != device ||
      context.width != 32 || context.height != 32 || target.width != 32 || target.height != 32 ||
      target.pixelFormat != MTLPixelFormatRGBA8Unorm || target.textureType != MTLTextureType2D ||
      target.sampleCount != 1 || !(target.usage & MTLTextureUsageRenderTarget) ||
      !(target.usage & MTLTextureUsageShaderRead)) {
    p.valid = false;
    return;
  }
  p.registry_id = device.registryID;
  if (!p.pipeline) p.pipeline = make_pipeline(device);
  if (!p.pipeline || p.pipeline.device != device) {
    p.valid = false;
    return;
  }
  // Only the moving scissor is written. Recycled pixels outside it must have
  // been cleared to transparent by the renderer before the callback.
  constexpr float colors[][4]{{1,0,0,1}, {0,1,0,1}, {1,1,0,1}, {0,1,1,1}};
  const MTLScissorRect box{2 + 5 * (p.phase % 3), 3 + 9 * (p.phase % 2), 18, 15};
  [encoder setRenderPipelineState:p.pipeline];
  [encoder setFragmentBytes:colors[p.phase % 4] length:sizeof(colors[0]) atIndex:0];
  [encoder setScissorRect:box];
  [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
  // This must not constrain the following UI or a sibling callback.
  const MTLScissorRect tiny{0,0,1,1};
  const MTLViewport viewport{0,0,1,1,0,1};
  [encoder setScissorRect:tiny];
  [encoder setViewport:viewport];
}
} // namespace

Job make_metal_job(unsigned phase, unsigned extent) {
  auto state = std::make_shared<MetalPattern>();
  state->phase = phase;
  auto pass = cgpui::make_metal_native_pass({.width = extent, .height = extent}, state, record_metal);
  if (!pass) std::fprintf(stderr, "%s\n", pass.error().message.c_str());
  return {pass.value_or(nullptr), state};
}

} // namespace lab::native
