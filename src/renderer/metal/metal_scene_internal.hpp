#pragma once

#include "cgpui/renderer/renderer_commands.hpp"
#include "cgpui/core/error.hpp"

#import <Metal/Metal.h>

#include <atomic>
#include <memory>
#include <vector>

namespace cgpui {

struct MetalFrameCommands;
struct MetalRendererState;
class SceneTexture;

struct MetalSceneTarget {
  std::weak_ptr<const ScenePass> source;
  __strong id<MTLTexture> color = nil;
  __strong id<MTLTexture> depth = nil;
  __strong id<MTLTexture> atlas = nil;
  std::weak_ptr<const SceneTexture> atlas_source;
  bool atlas_upload = false;
  __strong id<MTLBuffer> vertices = nil;
  __strong id<MTLBuffer> indices = nil;
  bool render = false;
};
using MetalSceneTargets = std::vector<MetalSceneTarget>;

struct MetalSceneCache {
  __strong id<MTLRenderPipelineState> pipeline = nil;
  __strong id<MTLDepthStencilState> depth = nil;
  MetalSceneTargets committed;
  std::atomic_bool failed{false};
};

Result<void> metal_ensure_scene_pipeline(MetalRendererState& state, const ScenePass& pass);
Result<void> metal_prepare_scene_atlas(id<MTLDevice> device, MetalSceneTarget& target,
                                      const ScenePass& scene);
Result<void> metal_record_scene(id<MTLCommandBuffer> buffer, MetalRendererState& state,
                                MetalSceneTarget& target, const ImageDraw& draw);
Result<void> metal_encode_scene_passes(id<MTLCommandBuffer> buffer, MetalRendererState& state,
                                       MetalFrameCommands& commands);
id<MTLTexture> metal_scene_texture(const MetalSceneTargets& targets, const ImageDraw& image);
void metal_publish_scene_passes(MetalSceneCache& cache, MetalSceneTargets& targets);

}  // namespace cgpui
