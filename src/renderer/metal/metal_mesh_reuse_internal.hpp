#pragma once

#include "../mesh_submission_internal.hpp"
#include "../planning/offscreen_slots_internal.hpp"

namespace cgpui::detail {

// Only a completed render of this exact immutable snapshot can skip work.
// A late completion must update its own token, never a recycled slot.
template<class Target>
void metal_assign_mesh_targets(std::vector<Target>& committed,
                               std::span<const MeshPass::Handle> requests,
                               std::vector<Target>& next) {
  next.swap(committed);
  committed.clear();
  if (next.size() < requests.size()) next.resize(requests.size());
  order_offscreen_slots<max_frame_meshes>(next, requests,
      [](const Target& slot) -> const Target& { return slot; });
  next.resize(requests.size());
  for (std::size_t i = 0; i < requests.size(); ++i) {
    auto& target = next[i];
    const auto& mesh = requests[i];
    if (target.width != mesh->width || target.height != mesh->height) target = Target{};
    // A graph input can be produced again even for the same immutable mesh.
    target.render = mesh->sampled() || target.snapshot.lock() != mesh || !target.ready || !target.ready->load();
    if (target.render) target.ready.reset();
    target.snapshot = mesh;
  }
}

} // namespace cgpui::detail
