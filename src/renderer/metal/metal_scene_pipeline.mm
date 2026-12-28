#include "metal_renderer_internal.hpp"
#include "../scene_submission_internal.hpp"

namespace cgpui {

// Keep the 3D pipeline lazy: ordinary UI frames don't require depth support.
Result<void> metal_ensure_scene_pipeline(MetalRendererState& state, const ScenePass& pass) {
  auto& cache = state.scenes;
  if (cache.pipeline != nil) return {};
  const auto& programs = detail::SceneSubmission::programs(pass);
  auto vertex = metal_compile_function(state, "cgpui_scene_vertex", programs.metal_vertex);
  if (!vertex) return std::unexpected(vertex.error());
  auto fragment = metal_compile_function(state, "cgpui_scene_fragment", programs.metal_fragment);
  if (!fragment) return std::unexpected(fragment.error());

  MTLRenderPipelineDescriptor* descriptor = [[MTLRenderPipelineDescriptor alloc] init];
  descriptor.vertexFunction = *vertex;
  descriptor.fragmentFunction = *fragment;
  descriptor.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA8Unorm;
  descriptor.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
  NSError* error = nil;
  id<MTLRenderPipelineState> pipeline =
      [state.device newRenderPipelineStateWithDescriptor:descriptor error:&error];
  if (pipeline == nil) {
    return std::unexpected(Error{
        .code = ErrorCode::renderer_initialization_failed,
        .message = error == nil ? "Metal scene requires an RGBA8/Depth32Float pipeline"
                                : std::string(error.localizedDescription.UTF8String)});
  }
  MTLDepthStencilDescriptor* depth = [[MTLDepthStencilDescriptor alloc] init];
  depth.depthCompareFunction = MTLCompareFunctionLess;
  depth.depthWriteEnabled = YES;
  cache.depth = [state.device newDepthStencilStateWithDescriptor:depth];
  if (cache.depth == nil) {
    return std::unexpected(Error{ErrorCode::renderer_initialization_failed,
                                 "Metal scene depth state creation failed"});
  }
  cache.pipeline = pipeline;
  return {};
}

}  // namespace cgpui
