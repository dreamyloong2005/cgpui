#include "metal_renderer_internal.hpp"
#include "../filter_submission_internal.hpp"

namespace cgpui {

Result<void> metal_ensure_filter_pipeline(MetalRendererState& state, const ImageFilter& filter) {
  if (state.filters.pipeline != nil) return {};
  const auto& programs = detail::FilterSubmission::programs(filter);
  auto vertex = metal_compile_function(state, "cgpui_filter_vertex", programs.metal_vertex);
  if (!vertex) return std::unexpected(vertex.error());
  auto fragment = metal_compile_function(state, "cgpui_filter_fragment", programs.metal_fragment);
  if (!fragment) return std::unexpected(fragment.error());

  // Intermediate values are premultiplied, never blended into an old pass.
  MTLRenderPipelineDescriptor* descriptor = [[MTLRenderPipelineDescriptor alloc] init];
  descriptor.vertexFunction = *vertex;
  descriptor.fragmentFunction = *fragment;
  descriptor.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA8Unorm;
  descriptor.colorAttachments[0].blendingEnabled = NO;
  NSError* error = nil;
  state.filters.pipeline = [state.device newRenderPipelineStateWithDescriptor:descriptor error:&error];
  if (state.filters.pipeline == nil) {
    return std::unexpected(Error{ErrorCode::renderer_initialization_failed,
        error == nil ? "Metal RGBA8 filter pipeline creation failed"
                     : std::string(error.localizedDescription.UTF8String)});
  }
  return {};
}

} // namespace cgpui
