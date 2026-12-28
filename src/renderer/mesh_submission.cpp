#include "mesh_submission_internal.hpp"

namespace cgpui {
namespace {
std::string_view mesh_source(std::span<const std::uint32_t> words) {
  return {reinterpret_cast<const char*>(words.data()), words.size_bytes()};
}
} // namespace

bool MeshPass::sampled() const noexcept { return program->sampled(); }
bool MeshProgram::sampled() const noexcept { return sampled_; }

std::span<const std::uint32_t> MeshProgram::dxil_vertex() const {
  if (metal_) return {};
  return stages_[0];
}
std::span<const std::uint32_t> MeshProgram::dxil_fragment() const {
  if (metal_) return {};
  return stages_[1];
}
std::span<const std::uint32_t> MeshProgram::spirv_vertex() const { return stages_[2]; }
std::span<const std::uint32_t> MeshProgram::spirv_fragment() const { return stages_[3]; }
std::string_view MeshProgram::metal_vertex() const { return metal_ ? mesh_source(stages_[0]) : std::string_view{}; }
std::string_view MeshProgram::metal_fragment() const { return metal_ ? mesh_source(stages_[1]) : std::string_view{}; }

void detail::MeshSubmission::record_render(const MeshPass& pass) noexcept {
  pass.renders_.fetch_add(1, std::memory_order_relaxed);
}

void detail::MeshSubmission::record_reuse(const MeshPass& pass) noexcept {
  pass.reuses_.fetch_add(1, std::memory_order_relaxed);
}

} // namespace cgpui
