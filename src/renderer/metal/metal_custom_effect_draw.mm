#include "metal_renderer_internal.hpp"

#include "../planning/effect_geometry_internal.hpp"

namespace cgpui {

Result<void> metal_prepare_effects(MetalRendererState& state, MetalFrameCommands& commands) {
  for (auto& effect : commands.effects) {
    // Reject incompatible packages even when culled, but only compile
    // pipelines for visible draws or an explicit prepare_effect request.
    const auto& draw = effect.draw;
    if (auto ok = metal_require_effect_target(draw.program); !ok) return ok;
    auto quad = build_effect_geometry(draw, state.scale);
    if (!quad) return std::unexpected(quad.error());
    if (quad->draws.empty()) continue;
    const auto clip = metal_resolve_clip(state.framebuffer_size, quad->draws.front().clip_rect, {});
    if (!clip.visible) continue;

    auto pipeline = metal_effect_pipeline(state, draw.program);
    if (!pipeline) return std::unexpected(pipeline.error());
    effect.pipeline = *pipeline;
    effect.scissor = clip.scissor;
    // Expand the shared quad into two triangles for Metal's vertex_id
    // wrapper. No per-draw vertex/index buffer allocation is needed.
    for (std::size_t i = 0; i < effect.vertices.size(); ++i) {
      const auto& v = quad->vertices[quad->indices[i]];
      effect.vertices[i] = simd_float4{v.position[0], v.position[1], v.uv[0], v.uv[1]};
    }
    const auto& first = quad->vertices.front();
    effect.uniforms = {.info = first.info, .coverage = {first.opacity, 0, 0, 0},
                       .params = first.params};
  }
  return {};
}

void metal_encode_effect(id<MTLRenderCommandEncoder> encoder, Size framebuffer_size,
                         const MetalEffectDraw& effect) {
  if (effect.pipeline == nil) return;
  const simd_float2 viewport{framebuffer_size.width, framebuffer_size.height};
  [encoder setScissorRect:effect.scissor];
  [encoder setRenderPipelineState:effect.pipeline];
  [encoder setVertexBytes:effect.vertices.data() length:sizeof(effect.vertices) atIndex:0];
  [encoder setVertexBytes:&viewport length:sizeof(viewport) atIndex:1];
  [encoder setFragmentBytes:&effect.uniforms length:sizeof(effect.uniforms) atIndex:0];
  [encoder drawPrimitives:MTLPrimitiveTypeTriangle
              vertexStart:0
              vertexCount:effect.vertices.size()];
}

}  // namespace cgpui
