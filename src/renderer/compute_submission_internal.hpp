#pragma once

#include "cgpui/renderer/compute_pass.hpp"

#include <cstddef>

namespace cgpui::detail {

inline constexpr std::size_t max_frame_computes = 4;
inline constexpr std::uint64_t max_compute_pixels = 4ull * 1024 * 1024;
inline constexpr std::uint64_t max_compute_inputs = ComputePass::max_inputs;

struct ComputeSubmission {
  static std::array<std::uint32_t, 8> constants(const ComputePass& pass) noexcept;
  static void record_dispatch(const ComputePass& pass) noexcept;
};

} // namespace cgpui::detail
