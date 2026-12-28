#include "dx12_offscreen_frame_internal.hpp"
#include "dx12_filter_internal.hpp"
#include "dx12_mesh_internal.hpp"
#include "dx12_compute_internal.hpp"
#include "dx12_native_pass_internal.hpp"
#include "dx12_scene_internal.hpp"
#include "dx12_state_internal.hpp"
#include "dx12_texture_renderer_internal.hpp"

namespace cgpui {

Result<void> dx12_record_offscreen_passes(Dx12State& state, std::span<const Dx12DrawCommand> draws,
                                          Dx12OffscreenUsage usage) {
  // Retire unused attachments without scanning an unrelated UI frame.
  const auto& renderer = *state.texture_renderer;
  if (usage.scenes || renderer.scenes) {
    if (auto ok = dx12_record_scene_passes(state, usage.scenes ? draws : draws.first(0)); !ok) return ok;
  }
  if (usage.filters || renderer.filters) {
    if (auto ok = dx12_record_filter_passes(state, usage.filters ? draws : draws.first(0)); !ok) return ok;
  }
  if (usage.computes || renderer.computes) {
    if (auto ok = dx12_record_compute_passes(state, usage.computes ? draws : draws.first(0)); !ok) return ok;
  }
  // Both filter and compute outputs must be shader-readable before a
  // sampled mesh consumes either of them, regardless of UI draw order.
  if (usage.meshes || renderer.meshes) {
    if (auto ok = dx12_record_mesh_passes(state, usage.meshes ? draws : draws.first(0)); !ok) return ok;
  }
  if (usage.native_passes || renderer.native_passes)
    return dx12_record_native_passes(state, usage.native_passes ? draws : draws.first(0));
  return {};
}

} // namespace cgpui
