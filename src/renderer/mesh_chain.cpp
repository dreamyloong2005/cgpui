#include "mesh_submission_internal.hpp"

namespace cgpui::detail {

std::span<const MeshPass::Handle> MeshChain::ordered() const noexcept {
  return std::span{meshes}.subspan(first);
}

MeshChain mesh_chain(const MeshPass::Handle& root) noexcept {
  MeshChain chain;
  for (auto* node = &root; *node && chain.first; node = &(*node)->mesh_input) {
    chain.meshes[--chain.first] = *node;
    if (!(*node)->mesh_input) {
      chain.compute = (*node)->compute_input;
      chain.filter = (*node)->filter_input;
    }
  }
  return chain;
}

} // namespace cgpui::detail
