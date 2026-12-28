#pragma once

#include "cgpui/core/error.hpp"
#include "cgpui/renderer/image_filter.hpp"
#include "cgpui/renderer/renderer_commands.hpp"

#import <Metal/Metal.h>

#include <atomic>
#include <memory>
#include <vector>

namespace cgpui {

struct MetalFrameCommands;
struct MetalRendererState;

struct MetalFilterTarget {
  std::weak_ptr<const ImageFilter> snapshot;
  std::uint32_t width = 0, height = 0;
  __strong id<MTLTexture> source = nil;
  __strong id<MTLTexture> scratch = nil;
  __strong id<MTLTexture> output = nil;
  std::shared_ptr<std::atomic_bool> uploaded;
};
using MetalFilterTargets = std::vector<MetalFilterTarget>;

struct MetalFilterCache {
  __strong id<MTLRenderPipelineState> pipeline = nil;
  MetalFilterTargets committed;
};

Result<void> metal_ensure_filter_pipeline(MetalRendererState& state, const ImageFilter& filter);
Result<void> metal_prepare_filter_target(id<MTLCommandBuffer> buffer, MetalFilterTarget& target,
                                         const ImageFilter& filter);
Result<void> metal_record_filter(id<MTLCommandBuffer> buffer, id<MTLRenderPipelineState> pipeline,
                                 const MetalFilterTarget& target, const ImageFilter& filter);
Result<void> metal_encode_filter_passes(id<MTLCommandBuffer> buffer, MetalRendererState& state,
                                        MetalFrameCommands& commands, std::span<const ImageFilter::Handle> requests);
id<MTLTexture> metal_filter_texture(const MetalFilterTargets& targets, const ImageDraw& image);
void metal_publish_filter_passes(MetalFilterCache& cache, MetalFilterTargets& targets);

} // namespace cgpui
