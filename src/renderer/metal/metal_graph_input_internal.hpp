#pragma once

#include "../mesh_submission_internal.hpp"

namespace cgpui::detail {

// Only this frame's already encoded outputs (or a validated S3 cache hit)
// are readable. A recycled same-size slot is not an identity match.
template<class Targets>
auto metal_graph_input(const Targets& frame, const MeshPass& mesh, std::size_t index) {
  using Texture = decltype(frame.mesh_targets[index].color);
  Texture source{};
  const auto matches = [&](const auto& target, const auto& input) {
    return target.width == mesh.width && target.height == mesh.height && target.snapshot.lock() == input;
  };
  if (mesh.compute_input) {
    for (const auto& target : frame.compute_targets)
      if (matches(target, mesh.compute_input)) source = target.output;
  } else if (mesh.filter_input) {
    for (const auto& target : frame.filter_targets)
      if (matches(target, mesh.filter_input)) source = target.output;
  } else if (mesh.mesh_input) {
    for (const auto& target : std::span{frame.mesh_targets}.first(index))
      if (matches(target, mesh.mesh_input)) source = target.color;
  }
  if (source == frame.mesh_targets[index].color) return Texture{};
  return source;
}

} // namespace cgpui::detail
