#include "metal_renderer_internal.hpp"

#include <algorithm>

namespace cgpui {

Result<void> metal_require_effect_target(const EffectHandle& program) {
  if (!program) return std::unexpected(Error{ErrorCode::invalid_argument, "Empty effect"});
  if (program->metal_vertex().empty() || program->metal_fragment().empty()) {
    return std::unexpected(Error{ErrorCode::unsupported_platform,
                                 "Rectangle effect package has no Metal target"});
  }
  return {};
}

Result<id<MTLRenderPipelineState>> metal_effect_pipeline(
    MetalRendererState& state, const EffectHandle& program) {
  if (auto ok = metal_require_effect_target(program); !ok) return std::unexpected(ok.error());

  // A normal Metal command buffer retains its encoded pipeline. Retiring
  // an expired program here cannot invalidate an earlier in-flight draw.
  auto& cache = state.effect_pipelines;
  std::erase_if(cache, [](const auto& entry) { return entry.program.expired(); });
  for (const auto& entry : cache)
    if (entry.program.lock() == program) return entry.pipeline;

  auto vertex = metal_compile_function(state, "vertex_main", program->metal_vertex());
  if (!vertex) return std::unexpected(vertex.error());
  auto fragment = metal_compile_function(state, "fragment_main", program->metal_fragment());
  if (!fragment) return std::unexpected(fragment.error());
  auto pipeline = metal_make_color_pipeline(state, *vertex, *fragment, true);
  if (!pipeline) return std::unexpected(pipeline.error());
  cache.push_back({program, *pipeline});
  return pipeline;
}

}  // namespace cgpui
