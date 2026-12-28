#pragma once

#include "cgpui/renderer/mesh_pass.hpp"

namespace cgpui::detail {

// Own geometry from the moment it is encoded, even when its producer
// hasn't been declared yet. No span in info borrows caller storage.
struct MeshSnapshot {
  MeshDescriptor info;
  std::vector<float> vertices;
  std::vector<std::uint32_t> indices;
  std::vector<MeshRange> ranges;
  std::shared_ptr<const ComputePass> compute;
  std::shared_ptr<const ImageFilter> filter;
  MeshPass::Handle mesh;

  static Result<MeshSnapshot> capture(const MeshDescriptor& desc, bool sampled);
};

} // namespace cgpui::detail
