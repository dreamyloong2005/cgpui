#pragma once

#include "cgpui/renderer/effect_draw.hpp"

#import <Metal/Metal.h>

#include <simd/simd.h>

#include <array>
#include <cstddef>
#include <memory>

namespace cgpui {

struct MetalFrameCommands;
struct MetalRendererState;

struct MetalEffectPipeline {
  std::weak_ptr<const EffectProgram> program;
  __strong id<MTLRenderPipelineState> pipeline = nil;
};

// Fragment buffer(0) in the S1 Metal wrapper. The slots are float4s, not
// individual scalar uniforms; preserve all eight even when a shader uses one.
struct alignas(16) MetalEffectUniforms {
  std::array<float, 4> info{};
  std::array<float, 4> coverage{};
  ShaderParams params{};
};
static_assert(offsetof(MetalEffectUniforms, coverage) == 16);
static_assert(offsetof(MetalEffectUniforms, params) == 32);
static_assert(sizeof(MetalEffectUniforms) == 160);

struct MetalEffectDraw {
  EffectDraw draw;
  __strong id<MTLRenderPipelineState> pipeline = nil;
  MTLScissorRect scissor{};
  std::array<simd_float4, 6> vertices{};
  MetalEffectUniforms uniforms{};
};

Result<void> metal_require_effect_target(const EffectHandle& program);
Result<id<MTLRenderPipelineState>> metal_effect_pipeline(
    MetalRendererState& state, const EffectHandle& program);
Result<void> metal_prepare_effects(MetalRendererState& state, MetalFrameCommands& commands);
void metal_encode_effect(id<MTLRenderCommandEncoder> encoder, Size framebuffer_size,
                         const MetalEffectDraw& effect);

}  // namespace cgpui
