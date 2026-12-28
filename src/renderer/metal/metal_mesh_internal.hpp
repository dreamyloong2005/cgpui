#pragma once

#include "cgpui/renderer/mesh_pass.hpp"

#import <Metal/Metal.h>

namespace cgpui {

struct ImageDraw;
struct MetalFrameCommands;
struct MetalRendererState;

struct MetalMeshTarget {
  std::weak_ptr<const MeshPass> snapshot;
  std::uint32_t width = 0, height = 0;
  __strong id<MTLTexture> color = nil;
  __strong id<MTLTexture> depth = nil;
  std::shared_ptr<std::atomic_bool> ready;
  bool render = false;
};
using MetalMeshTargets = std::vector<MetalMeshTarget>;

struct MetalMeshPipeline {
  std::weak_ptr<const MeshProgram> program;
  MeshBlend blend;
  __strong id<MTLRenderPipelineState> pipeline = nil;
};

struct MetalMeshDepth {
  MeshDepth compare;
  bool write;
  __strong id<MTLDepthStencilState> state = nil;
};

struct MetalMeshCache {
  std::vector<MetalMeshPipeline> pipelines;
  std::vector<MetalMeshDepth> depths;
  MetalMeshTargets committed;
};

struct MetalMeshBindings {
  __strong id<MTLRenderPipelineState> pipeline = nil;
  __strong id<MTLDepthStencilState> depth = nil;
};

void metal_reserve_mesh_pipelines(MetalMeshCache& cache, std::span<const MeshPass::Handle> requests);
Result<id<MTLRenderPipelineState>> metal_mesh_pipeline(MetalRendererState& state, const MeshPass& mesh);
Result<id<MTLDepthStencilState>> metal_mesh_depth(MetalRendererState& state, const MeshPass& mesh);
Result<void> metal_record_mesh(id<MTLCommandBuffer> buffer, MetalRendererState& state,
                               MetalMeshTarget& target, const MeshPass& mesh,
                               const MetalMeshBindings& bindings, id<MTLTexture> source);
Result<void> metal_encode_mesh_passes(id<MTLCommandBuffer> buffer, MetalRendererState& state,
                                      MetalFrameCommands& commands, std::span<const MeshPass::Handle> requests,
                                      std::span<const MetalMeshBindings> bindings);
id<MTLTexture> metal_mesh_texture(const MetalMeshTargets& targets, const ImageDraw& image);
void metal_publish_mesh_passes(MetalMeshCache& cache, MetalMeshTargets& targets);

} // namespace cgpui
