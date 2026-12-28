#include "metal_renderer_internal.hpp"

#include <algorithm>
#include <string>

namespace cgpui {

// The vertex layout is a small uniform, not part of the pipeline. Depth
// comparison/write have their own states. Keep at most one PSO per visible
// (program, blend) pair; the ordered command buffer retains in-flight users.
void metal_reserve_mesh_pipelines(MetalMeshCache& cache, std::span<const MeshPass::Handle> requests) {
  std::erase_if(cache.pipelines, [&](const auto& entry) {
    const auto program = entry.program.lock();
    return std::ranges::none_of(requests, [&](const auto& mesh) {
      return mesh->program == program && mesh->blend == entry.blend;
    });
  });
}

Result<id<MTLRenderPipelineState>> metal_mesh_pipeline(MetalRendererState& state, const MeshPass& mesh) {
  auto& pipelines = state.meshes.pipelines;
  for (const auto& entry : pipelines)
    if (entry.program.lock() == mesh.program && entry.blend == mesh.blend) return entry.pipeline;

  auto vertex = metal_compile_function(state, "vertex_main", mesh.program->metal_vertex());
  if (!vertex) return std::unexpected(vertex.error());
  auto fragment = metal_compile_function(state, "fragment_main", mesh.program->metal_fragment());
  if (!fragment) return std::unexpected(fragment.error());
  MTLRenderPipelineDescriptor* descriptor = [[MTLRenderPipelineDescriptor alloc] init];
  descriptor.vertexFunction = *vertex;
  descriptor.fragmentFunction = *fragment;
  descriptor.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
  MTLRenderPipelineColorAttachmentDescriptor* color = descriptor.colorAttachments[0];
  color.pixelFormat = MTLPixelFormatRGBA8Unorm;
  // Keep the opaque clear alpha intact. UI composition must not multiply
  // the shader's straight alpha a second time.
  color.writeMask = MTLColorWriteMaskRed | MTLColorWriteMaskGreen | MTLColorWriteMaskBlue;
  color.blendingEnabled = mesh.blend == MeshBlend::source_over;
  color.sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
  color.destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
  NSError* error = nil;
  id<MTLRenderPipelineState> pipeline =
      [state.device newRenderPipelineStateWithDescriptor:descriptor error:&error];
  if (pipeline == nil)
    return std::unexpected(Error{ErrorCode::renderer_initialization_failed,
        error == nil ? "Metal mesh pipeline creation failed" : std::string(error.localizedDescription.UTF8String)});
  pipelines.push_back({mesh.program, mesh.blend, pipeline});
  return pipeline;
}

Result<id<MTLDepthStencilState>> metal_mesh_depth(MetalRendererState& state, const MeshPass& mesh) {
  auto& depths = state.meshes.depths;
  for (const auto& entry : depths)
    if (entry.compare == mesh.depth && entry.write == mesh.depth_write) return entry.state;

  MTLDepthStencilDescriptor* descriptor = [[MTLDepthStencilDescriptor alloc] init];
  switch (mesh.depth) {
    case MeshDepth::less: descriptor.depthCompareFunction = MTLCompareFunctionLess; break;
    case MeshDepth::less_equal: descriptor.depthCompareFunction = MTLCompareFunctionLessEqual; break;
    case MeshDepth::always: descriptor.depthCompareFunction = MTLCompareFunctionAlways; break;
  }
  descriptor.depthWriteEnabled = mesh.depth_write;
  id<MTLDepthStencilState> depth = [state.device newDepthStencilStateWithDescriptor:descriptor];
  if (depth == nil)
    return std::unexpected(Error{ErrorCode::renderer_initialization_failed, "Metal mesh depth state creation failed"});
  depths.push_back({mesh.depth, mesh.depth_write, depth});
  return depth;
}

} // namespace cgpui
