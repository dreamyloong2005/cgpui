#include "metal_renderer_internal.hpp"
#include "metal_compute_reuse_internal.hpp"
#include "../compute_completion_observer_internal.hpp"

#include <algorithm>
#include <array>

namespace cgpui {

Result<void> metal_encode_compute_passes(id<MTLCommandBuffer> buffer, MetalRendererState& state,
                                         MetalFrameCommands& commands, std::span<const ComputePass::Handle> requests) {
  auto& cache = state.computes;
  std::erase_if(cache.pipelines, [&](const auto& entry) {
    const auto program = entry.program.lock();
    return std::ranges::none_of(requests, [&](const auto& job) { return job->program == program; });
  });
  // Validate every visible program before taking any slot or staging input.
  std::array<MetalComputePipeline, detail::max_frame_computes> pipelines{};
  for (std::size_t i = 0; i < requests.size(); ++i) {
    auto pipeline = metal_compute_pipeline(state, requests[i]->program);
    if (!pipeline) return std::unexpected(pipeline.error());
    pipelines[i] = *pipeline;
  }
  auto& targets = commands.compute_targets;
  detail::metal_assign_compute_targets(cache.committed, requests, targets);
  for (std::size_t i = 0; i < targets.size(); ++i) {
    if (auto ok = metal_prepare_compute_target(buffer, targets[i], *requests[i]); !ok) return ok;
    if (auto ok = metal_record_compute(buffer, pipelines[i], targets[i], *requests[i]); !ok) return ok;
  }
  return {};
}

void metal_observe_compute_completion(id<MTLCommandBuffer> buffer, const MetalFrameCommands& commands) {
  const auto& targets = commands.compute_targets;
  // One probe-only callback covers all dispatches on this command buffer,
  // including frames with no upload and no pixel capture. Never retain the observer.
  if (auto* observer = detail::ComputeCompletionObserver::current) {
    const auto report = observer->record(targets.size(), commands.capture_requested);
    [buffer addCompletedHandler:^(id<MTLCommandBuffer> completed) {
      report(completed.status == MTLCommandBufferStatusCompleted);
    }];
  }
}

id<MTLTexture> metal_compute_texture(const MetalComputeTargets& targets, const ImageDraw& image) {
  for (const auto& target : targets)
    if (target.snapshot.lock() == image.compute) return target.output;
  return nil;
}

void metal_publish_compute_passes(MetalComputeCache& cache, MetalComputeTargets& targets) {
  cache.committed.swap(targets);
  targets.clear();
  if (cache.committed.empty()) cache.pipelines.clear();
  for (const auto& target : cache.committed)
    if (auto job = target.snapshot.lock()) detail::ComputeSubmission::record_dispatch(*job);
}

} // namespace cgpui
