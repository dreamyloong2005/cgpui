#include "metal_renderer_internal.hpp"
#include "metal_mesh_reuse_internal.hpp"
#include "metal_graph_input_internal.hpp"

namespace cgpui {

Result<void> metal_encode_mesh_passes(id<MTLCommandBuffer> buffer, MetalRendererState& state,
                                      MetalFrameCommands& commands, std::span<const MeshPass::Handle> requests,
                                      std::span<const MetalMeshBindings> bindings) {
  auto& targets = commands.mesh_targets;
  // Don't consume any slot for a wrong target or an over-budget frame.
  // After reservation an aborted recording discards its uncommitted slots.
  detail::metal_assign_mesh_targets(state.meshes.committed, requests, targets);
  for (std::size_t i = 0; i < targets.size(); ++i) {
    if (!targets[i].render) continue;
    const auto& mesh = *requests[i];
    id<MTLTexture> source = nil;
    if (mesh.sampled()) {
      source = detail::metal_graph_input(commands, mesh, i);
      if (source == nil)
        return std::unexpected(Error{ErrorCode::invalid_argument, "Missing Metal graph input"});
    }
    if (auto ok = metal_record_mesh(buffer, state, targets[i], mesh, bindings[i], source); !ok) return ok;
  }
  return {};
}

id<MTLTexture> metal_mesh_texture(const MetalMeshTargets& targets, const ImageDraw& image) {
  for (const auto& target : targets)
    if (target.snapshot.lock() == image.mesh) return target.color;
  return nil;
}

void metal_publish_mesh_passes(MetalMeshCache& cache, MetalMeshTargets& targets) {
  cache.committed.swap(targets);
  targets.clear();
  if (cache.committed.empty()) {
    cache.pipelines.clear();
    cache.depths.clear();
  }
  for (const auto& target : cache.committed) {
    if (auto mesh = target.snapshot.lock()) {
      if (target.render) detail::MeshSubmission::record_render(*mesh);
      else detail::MeshSubmission::record_reuse(*mesh);
    }
  }
}

} // namespace cgpui
