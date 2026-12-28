#pragma once

#include "../compute_submission_internal.hpp"
#include "../filter_submission_internal.hpp"
#include "../mesh_submission_internal.hpp"
#include "../native_submission_internal.hpp"

#include <array>
#include <span>

namespace cgpui::detail {

template<class Handle, std::size_t Capacity>
struct MetalPassBatch {
  std::array<Handle, Capacity> slots{};
  std::size_t count = 0;
  std::uint64_t pixels = 0;

  [[nodiscard]] std::span<const Handle> requests() const noexcept {
    return std::span{slots}.first(count);
  }
};

// One disposable plan for the visible draws. Do not start encoding a partial
// plan: a hidden producer can exhaust a different budget from its consumer.
struct MetalPassPlan {
  MetalPassBatch<ImageFilter::Handle, max_frame_filters> filters;
  MetalPassBatch<ComputePass::Handle, max_frame_computes> computes;
  MetalPassBatch<MeshPass::Handle, max_frame_meshes> meshes;
  MetalPassBatch<NativePass::Handle, max_frame_native_passes> native;
  std::uint64_t inputs = 0;

  [[nodiscard]] Result<void> add(const ImageFilter::Handle& filter);
  [[nodiscard]] Result<void> add(const ComputePass::Handle& job);
  [[nodiscard]] Result<void> add(const MeshPass::Handle& root);
  [[nodiscard]] Result<void> add(const NativePass::Handle& pass);
  [[nodiscard]] Result<void> validate_limits(std::size_t threads, std::size_t buffer_bytes) const;
};

} // namespace cgpui::detail
