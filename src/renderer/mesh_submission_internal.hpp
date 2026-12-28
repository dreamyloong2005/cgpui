#pragma once

#include "cgpui/renderer/mesh_pass.hpp"

#include <cstddef>

namespace cgpui::detail {

inline constexpr std::size_t max_frame_meshes = 4;
inline constexpr std::uint64_t max_mesh_pixels = 4ull * 1024 * 1024;

// Compiled graphs have one input per mesh and share the frame's target cap.
// Ordered storage includes the requested output, last. No frame heap work.
struct MeshChain {
  std::shared_ptr<const ComputePass> compute;
  std::shared_ptr<const ImageFilter> filter;
  std::array<MeshPass::Handle, max_frame_meshes> meshes;
  std::size_t first = max_frame_meshes;
  [[nodiscard]] std::span<const MeshPass::Handle> ordered() const noexcept;
};
[[nodiscard]] MeshChain mesh_chain(const MeshPass::Handle& root) noexcept;

struct MeshSubmission {
  static void record_render(const MeshPass& pass) noexcept;
  static void record_reuse(const MeshPass& pass) noexcept;
};

} // namespace cgpui::detail
