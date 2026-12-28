#include "metal_renderer_internal.hpp"
#include "metal_depth_internal.hpp"
#include "../mesh_image_observer_internal.hpp"

namespace cgpui {
namespace {

id<MTLTexture> allocate(id<MTLDevice> device, const MeshPass& mesh, detail::MeshImage role) {
  const auto format = role == detail::MeshImage::color ? MTLPixelFormatRGBA8Unorm : MTLPixelFormatDepth32Float;
  id<MTLTexture> texture = metal_depth_attachment(device, mesh.width, mesh.height, format);
  if (auto* observer = detail::MeshImageObserver::current; observer && texture != nil)
    observer->native_texture(role, (__bridge void*)texture);
  return texture;
}

} // namespace

Result<void> metal_record_mesh(id<MTLCommandBuffer> buffer, MetalRendererState& state,
                               MetalMeshTarget& target, const MeshPass& mesh,
                               const MetalMeshBindings& bindings, id<MTLTexture> source) {
  if (!target.width) {
    target.color = allocate(state.device, mesh, detail::MeshImage::color);
    target.depth = allocate(state.device, mesh, detail::MeshImage::depth);
    if (target.color == nil || target.depth == nil)
      return std::unexpected(Error{ErrorCode::renderer_initialization_failed, "Metal mesh attachment allocation failed"});
    target.width = mesh.width;
    target.height = mesh.height;
  }

  // Command buffers retain the immutable uploads until completion. A cached
  // result needs only the textures, never host-writable geometry in flight.
  id<MTLBuffer> vertices = [state.device newBufferWithBytes:mesh.vertices.data()
      length:mesh.vertices.size() * sizeof(float) options:MTLResourceStorageModeShared];
  id<MTLBuffer> indices = [state.device newBufferWithBytes:mesh.indices.data()
      length:mesh.indices.size() * sizeof(std::uint32_t) options:MTLResourceStorageModeShared];
  if (vertices == nil || indices == nil)
    return std::unexpected(Error{ErrorCode::renderer_initialization_failed, "Metal mesh geometry upload failed"});

  MTLRenderPassDescriptor* pass = metal_depth_pass(target.color, target.depth, mesh.clear);
  id<MTLRenderCommandEncoder> encoder = [buffer renderCommandEncoderWithDescriptor:pass];
  if (encoder == nil)
    return std::unexpected(Error{ErrorCode::frame_acquisition_failed, "Metal mesh render encoder creation failed"});
  static_assert(sizeof(float) == 4 && sizeof(mesh.params) == 64);
  const auto [stride, position, color] = mesh.layout;
  const std::uint32_t layout[]{stride / 4, position / 4, color / 4, 0};
  [encoder setRenderPipelineState:bindings.pipeline];
  [encoder setDepthStencilState:bindings.depth];
  [encoder setCullMode:MTLCullModeNone];
  [encoder setVertexBuffer:vertices offset:0 atIndex:0];
  [encoder setVertexBytes:mesh.params.data() length:sizeof(mesh.params) atIndex:1];
  [encoder setVertexBytes:layout length:sizeof(layout) atIndex:2];
  [encoder setFragmentBytes:mesh.params.data() length:sizeof(mesh.params) atIndex:0];
  if (source != nil) [encoder setFragmentTexture:source atIndex:0];
  for (const auto& range : mesh.ranges) {
    [encoder drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                       indexCount:range.index_count
                        indexType:MTLIndexTypeUInt32
                      indexBuffer:indices
                indexBufferOffset:range.first_index * sizeof(std::uint32_t)];
  }
  [encoder endEncoding];

  if (mesh.sampled()) return {};
  auto ready = std::make_shared<std::atomic_bool>(false);
  target.ready = ready;
  [buffer addCompletedHandler:^(id<MTLCommandBuffer> completed) {
    ready->store(completed.status == MTLCommandBufferStatusCompleted);
  }];
  return {};
}

} // namespace cgpui
