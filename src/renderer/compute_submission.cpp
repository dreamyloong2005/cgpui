#include "compute_submission_internal.hpp"

namespace cgpui {
namespace {
std::string_view compute_source(std::span<const std::uint32_t> words) {
  return {reinterpret_cast<const char*>(words.data()), words.size_bytes()};
}
} // namespace

std::uint32_t ComputeProgram::group_size() const { return group_size_; }
std::span<const std::uint32_t> ComputeProgram::dxil_compute() const {
  if (metal_) return {};
  return stages_[0];
}
std::span<const std::uint32_t> ComputeProgram::dxil_vertex() const {
  if (metal_) return {};
  return stages_[1];
}
std::span<const std::uint32_t> ComputeProgram::dxil_fragment() const {
  if (metal_) return {};
  return stages_[2];
}
std::span<const std::uint32_t> ComputeProgram::spirv_compute() const { return stages_[3]; }
std::span<const std::uint32_t> ComputeProgram::spirv_vertex() const { return stages_[4]; }
std::span<const std::uint32_t> ComputeProgram::spirv_fragment() const { return stages_[5]; }
std::string_view ComputeProgram::metal_compute() const {
  return metal_ ? compute_source(stages_[0]) : std::string_view{};
}
std::string_view ComputeProgram::metal_vertex() const {
  return metal_ ? compute_source(stages_[1]) : std::string_view{};
}
std::string_view ComputeProgram::metal_fragment() const {
  return metal_ ? compute_source(stages_[2]) : std::string_view{};
}

std::array<std::uint32_t, 8> detail::ComputeSubmission::constants(const ComputePass& pass) noexcept {
  const auto [x, y, z, w] = pass.user;
  return {static_cast<std::uint32_t>(pass.input.size()), pass.output_count, pass.width, pass.height,
          x, y, z, w};
}

void detail::ComputeSubmission::record_dispatch(const ComputePass& pass) noexcept {
  pass.dispatches_.fetch_add(1, std::memory_order_relaxed);
}

} // namespace cgpui
