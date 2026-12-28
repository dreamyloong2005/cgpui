#include "metal_renderer_internal.hpp"
#include "metal_filter_reuse_internal.hpp"

namespace cgpui {

Result<void> metal_encode_filter_passes(id<MTLCommandBuffer> buffer, MetalRendererState& state,
                                        MetalFrameCommands& commands, std::span<const ImageFilter::Handle> requests) {
  // Assign only after complete validation. If later recording fails, the
  // uncommitted targets die with the frame and cannot become cache hits.
  auto& targets = commands.filter_targets;
  detail::metal_assign_filter_targets(state.filters.committed, requests, targets);
  for (std::size_t i = 0; i < targets.size(); ++i) {
    auto& target = targets[i];
    const auto& filter = requests[i];
    if (auto ok = metal_prepare_filter_target(buffer, target, *filter); !ok) return ok;
    if (auto ok = metal_record_filter(buffer, state.filters.pipeline, target, *filter); !ok) return ok;
    target.snapshot = filter;
  }
  return {};
}

id<MTLTexture> metal_filter_texture(const MetalFilterTargets& targets, const ImageDraw& image) {
  for (const auto& target : targets)
    if (target.snapshot.lock() == image.filter) return target.output;
  return nil;
}

void metal_publish_filter_passes(MetalFilterCache& cache, MetalFilterTargets& targets) {
  cache.committed.swap(targets);
  targets.clear();
  for (const auto& target : cache.committed)
    if (auto filter = target.snapshot.lock()) detail::FilterSubmission::record_render(*filter);
}

} // namespace cgpui
