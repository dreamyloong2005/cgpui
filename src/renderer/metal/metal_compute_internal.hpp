#pragma once

#include "cgpui/renderer/compute_pass.hpp"

#import <Metal/Metal.h>

namespace cgpui {

struct ImageDraw;
struct MetalFrameCommands;
struct MetalRendererState;

struct MetalComputeTarget {
  std::weak_ptr<const ComputePass> snapshot;
  std::uint32_t width = 0, height = 0, input_count = 0, output_count = 0;
  __strong id<MTLBuffer> input = nil;
  __strong id<MTLBuffer> sums = nil;
  __strong id<MTLTexture> output = nil;
  std::shared_ptr<std::atomic_bool> uploaded;
};
using MetalComputeTargets = std::vector<MetalComputeTarget>;

struct MetalComputePipeline {
  std::weak_ptr<const ComputeProgram> program;
  __strong id<MTLComputePipelineState> kernel = nil;
  __strong id<MTLRenderPipelineState> display = nil;
};

struct MetalComputeCache {
  std::vector<MetalComputePipeline> pipelines;
  MetalComputeTargets committed;
};

Result<MetalComputePipeline> metal_compute_pipeline(MetalRendererState& state, const ComputeProgram::Handle& program);
Result<void> metal_prepare_compute_target(id<MTLCommandBuffer> buffer, MetalComputeTarget& target,
                                         const ComputePass& job);
Result<void> metal_record_compute(id<MTLCommandBuffer> buffer, const MetalComputePipeline& pipeline,
                                  const MetalComputeTarget& target, const ComputePass& job);
Result<void> metal_encode_compute_passes(id<MTLCommandBuffer> buffer, MetalRendererState& state,
                                         MetalFrameCommands& commands, std::span<const ComputePass::Handle> requests);
void metal_observe_compute_completion(id<MTLCommandBuffer> buffer, const MetalFrameCommands& commands);
id<MTLTexture> metal_compute_texture(const MetalComputeTargets& targets, const ImageDraw& image);
void metal_publish_compute_passes(MetalComputeCache& cache, MetalComputeTargets& targets);

} // namespace cgpui
