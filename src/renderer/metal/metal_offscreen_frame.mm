#include "metal_offscreen_frame_internal.hpp"
#include "metal_renderer_internal.hpp"
#include "metal_pass_plan_internal.hpp"
#include "../renderer_image_validation_internal.hpp"

namespace cgpui {

Result<void> metal_encode_offscreen_passes(id<MTLCommandBuffer> buffer, MetalRendererState& state,
                                           MetalFrameCommands& commands) {
  detail::MetalPassPlan plan;
  for (const auto& draw : commands.image_draws) {
    if (!draw.mesh && !draw.compute && !draw.filter && !draw.native_pass) continue;
    if (auto ok = renderer_validate_image_draw(draw); !ok) return std::unexpected(ok.error());
    if (!metal_resolve_clip(state.framebuffer_size, draw.clip_rect, draw.clip_stack).visible) continue;
    auto added = draw.mesh ? plan.add(draw.mesh) : draw.compute ? plan.add(draw.compute) :
                 draw.filter ? plan.add(draw.filter) : plan.add(draw.native_pass);
    if (!added) return added;
  }

  const auto computes = plan.computes.requests();
  const auto filters = plan.filters.requests();
  const auto meshes = plan.meshes.requests();
  if (!computes.empty()) {
    if (auto ok = plan.validate_limits(state.device.maxThreadsPerThreadgroup.width,
                                       state.device.maxBufferLength); !ok) return ok;
  }
  // Prepare consumers before their producers take any slots. In particular a
  // broken S5 shader must not stage S2/S4 inputs or discard a ready S3 color.
  std::array<MetalMeshBindings, detail::max_frame_meshes> bindings{};
  if (!meshes.empty()) metal_reserve_mesh_pipelines(state.meshes, meshes);
  for (std::size_t i = 0; i < meshes.size(); ++i) {
    auto pipeline = metal_mesh_pipeline(state, *meshes[i]);
    if (!pipeline) return std::unexpected(pipeline.error());
    auto depth = metal_mesh_depth(state, *meshes[i]);
    if (!depth) return std::unexpected(depth.error());
    bindings[i] = {*pipeline, *depth};
  }
  if (!filters.empty()) {
    if (auto ok = metal_ensure_filter_pipeline(state, *filters.front()); !ok) return ok;
  }
  const auto native = plan.native.requests();
  if (!native.empty()) {
    if (auto ok = metal_prepare_native_targets(state.device, state.native, native, commands.native_targets); !ok)
      return ok;
  }

  // Tracked textures and one ordered command buffer: no host readback,
  // synthetic image draws or per-edge synchronization.
  if (!computes.empty()) {
    if (auto ok = metal_encode_compute_passes(buffer, state, commands, computes); !ok) return ok;
  }
  if (!filters.empty()) {
    if (auto ok = metal_encode_filter_passes(buffer, state, commands, filters); !ok) return ok;
  }
  if (meshes.empty()) return {};
  return metal_encode_mesh_passes(buffer, state, commands, meshes, std::span{bindings}.first(meshes.size()));
}

} // namespace cgpui
