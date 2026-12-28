#include "cgpui/renderer/compute_program.hpp"
#include "../shader_package_internal.hpp"
#include "../shader_stages_internal.hpp"

#include <utility>

namespace cgpui {

Result<ComputeProgram::Handle> ComputeProgram::load(std::span<const std::byte> package) {
  std::array<std::vector<std::uint32_t>, 9> stages;
  auto threads = detail::load_shader_package(package, detail::ShaderPackage::compute, stages);
  if (!threads) return std::unexpected(threads.error());
  using enum detail::ShaderStage;
  const bool dx = !stages[0].empty(), vk = !stages[3].empty();
  if (dx && !detail::dxil_stage(stages[0], compute, *threads))
    return std::unexpected(Error{ErrorCode::invalid_argument, "S4 DXIL compute stage or workgroup mismatch"});
  if (vk && !detail::spirv_stage(stages[3], compute, *threads))
    return std::unexpected(Error{ErrorCode::invalid_argument, "S4 SPIR-V compute stage or workgroup mismatch"});
  if ((dx && (!detail::dxil_stage(stages[1], vertex) || !detail::dxil_stage(stages[2], fragment))) ||
      (vk && (!detail::spirv_stage(stages[4], vertex) || !detail::spirv_stage(stages[5], fragment))))
    return std::unexpected(Error{ErrorCode::invalid_argument, "S4 result stage or entry point mismatch"});
  std::shared_ptr<ComputeProgram> program(new ComputeProgram);
  program->group_size_ = *threads;
  program->metal_ = !stages[6].empty();
  for (std::size_t i = 0; i < program->stages_.size(); ++i)
    program->stages_[i] = std::move(stages[program->metal_ && i < 3 ? 6 + i : i]);
  if (program->metal_ && (!detail::metal_stage(program->metal_compute(), compute, *threads) ||
                          !detail::metal_stage(program->metal_vertex(), vertex) ||
                          !detail::metal_stage(program->metal_fragment(), fragment)))
    return std::unexpected(Error{ErrorCode::invalid_argument, "S4 Metal stage, entry point or group mismatch"});
  return program;
}

} // namespace cgpui
