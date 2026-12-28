#include "metal_renderer_internal.hpp"
#include "metal_depth_internal.hpp"
#include "../scene_image_observer_internal.hpp"

#include "cgpui/renderer/scene_pass.hpp"

namespace cgpui {
namespace {

id<MTLTexture> make_attachment(id<MTLDevice> device, const ImageAssetDescriptor& size,
                               MTLPixelFormat format) {
  id<MTLTexture> texture = metal_depth_attachment(device, size.pixel_width, size.pixel_height, format);
  if (auto* observer = detail::SceneImageObserver::current; observer && texture != nil)
    observer->native_texture(format == MTLPixelFormatDepth32Float ? detail::SceneImage::depth :
        detail::SceneImage::color, (__bridge void*)texture);
  return texture;
}

Result<void> prepare_target(id<MTLDevice> device, MetalSceneTarget& target, const ImageDraw& draw) {
  if (target.color == nil) {
    target.color = make_attachment(device, draw.asset, MTLPixelFormatRGBA8Unorm);
    target.depth = make_attachment(device, draw.asset, MTLPixelFormatDepth32Float);
    if (target.color == nil || target.depth == nil) {
      return std::unexpected(Error{ErrorCode::renderer_initialization_failed,
                                   "Metal scene color/depth attachment allocation failed"});
    }
  }

  // A camera change can share immutable geometry. Never update a buffer
  // in place: an earlier command buffer may still reference it.
  const auto previous = target.source.lock();
  const auto& scene = *draw.scene;
  if (previous && &previous->vertices == &scene.vertices && &previous->indices == &scene.indices)
    return {};
  static_assert(sizeof(SceneVertex) == 48 && offsetof(SceneVertex, uv) == 36 && sizeof(ScenePass::Matrix) == 64);
  target.vertices = [device newBufferWithBytes:scene.vertices.data()
                                        length:scene.vertices.size() * sizeof(SceneVertex)
                                       options:MTLResourceStorageModeShared];
  target.indices = [device newBufferWithBytes:scene.indices.data()
                                       length:scene.indices.size() * sizeof(std::uint32_t)
                                      options:MTLResourceStorageModeShared];
  if (target.vertices == nil || target.indices == nil) {
    return std::unexpected(Error{ErrorCode::renderer_initialization_failed,
                                 "Metal scene geometry upload failed"});
  }
  return {};
}

}  // namespace

Result<void> metal_record_scene(id<MTLCommandBuffer> buffer, MetalRendererState& state,
                                MetalSceneTarget& target, const ImageDraw& draw) {
  if (auto ok = prepare_target(state.device, target, draw); !ok) return ok;
  const auto& scene = *draw.scene;
  if (auto ok = metal_prepare_scene_atlas(state.device, target, scene); !ok) return ok;
  MTLRenderPassDescriptor* pass = metal_depth_pass(target.color, target.depth, scene.clear);
  id<MTLRenderCommandEncoder> encoder = [buffer renderCommandEncoderWithDescriptor:pass];
  if (encoder == nil) {
    return std::unexpected(Error{ErrorCode::frame_acquisition_failed,
                                 "Metal scene render encoder creation failed"});
  }
  [encoder setRenderPipelineState:state.scenes.pipeline];
  [encoder setDepthStencilState:state.scenes.depth];
  [encoder setCullMode:MTLCullModeNone];
  [encoder setVertexBuffer:target.vertices offset:0 atIndex:0];
  [encoder setVertexBytes:scene.clip_from_world.data() length:sizeof(ScenePass::Matrix) atIndex:1];
  [encoder setFragmentTexture:target.atlas atIndex:0];
  [encoder setFragmentSamplerState:state.pipelines.linear_sampler atIndex:0];
  [encoder drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                     indexCount:scene.indices.size()
                      indexType:MTLIndexTypeUInt32
                    indexBuffer:target.indices
              indexBufferOffset:0];
  [encoder endEncoding];
  return {};
}

}  // namespace cgpui
