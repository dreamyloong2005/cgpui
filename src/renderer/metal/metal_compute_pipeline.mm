#include "metal_renderer_internal.hpp"

#include <string>

namespace cgpui {

Result<MetalComputePipeline> metal_compute_pipeline(MetalRendererState& state, const ComputeProgram::Handle& program) {
  auto& pipelines = state.computes.pipelines;
  for (const auto& entry : pipelines)
    if (entry.program.lock() == program) return entry;

  const auto name = "compute_main_" + std::to_string(program->group_size());
  auto function = metal_compile_function(state, name.c_str(), program->metal_compute());
  if (!function) return std::unexpected(function.error());
  NSError* error = nil;
  id<MTLComputePipelineState> kernel = [state.device newComputePipelineStateWithFunction:*function error:&error];
  if (kernel == nil)
    return std::unexpected(Error{ErrorCode::renderer_initialization_failed,
        error == nil ? "Metal compute pipeline creation failed" : std::string(error.localizedDescription.UTF8String)});
  if (program->group_size() > kernel.maxTotalThreadsPerThreadgroup)
    return std::unexpected(Error{ErrorCode::unsupported_platform, "Metal compute pipeline group limit exceeded"});

  auto vertex = metal_compile_function(state, "vertex_main", program->metal_vertex());
  if (!vertex) return std::unexpected(vertex.error());
  auto fragment = metal_compile_function(state, "fragment_main", program->metal_fragment());
  if (!fragment) return std::unexpected(fragment.error());
  auto display = metal_make_color_pipeline(state, *vertex, *fragment, false, MTLPixelFormatRGBA8Unorm);
  if (!display) return std::unexpected(display.error());
  pipelines.push_back({program, kernel, *display});
  return pipelines.back();
}

} // namespace cgpui
