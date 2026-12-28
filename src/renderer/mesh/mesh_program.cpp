#include "cgpui/renderer/mesh_program.hpp"
#include "../shader_package_internal.hpp"
#include "../shader_stages_internal.hpp"

#include <utility>

namespace cgpui {

MeshProgram::MeshProgram(bool sampled, bool metal) : sampled_(sampled), metal_(metal) {}

Result<MeshProgram::Handle> MeshProgram::load(std::span<const std::byte> package) {
  return load_impl(package, false);
}

Result<MeshProgram::Handle> MeshProgram::load_impl(std::span<const std::byte> package, bool sampled) {
  std::array<std::vector<std::uint32_t>, 6> stages;
  const auto kind = sampled ? detail::ShaderPackage::graph_mesh : detail::ShaderPackage::mesh;
  if (auto ok = detail::load_shader_package(package, kind, stages); !ok) return std::unexpected(ok.error());
  using enum detail::ShaderStage;
  if ((!stages[0].empty() && (!detail::dxil_stage(stages[0], vertex) || !detail::dxil_stage(stages[1], fragment))) ||
      (!stages[2].empty() && (!detail::spirv_stage(stages[2], vertex) || !detail::spirv_stage(stages[3], fragment))))
    return std::unexpected(Error{ErrorCode::invalid_argument, "Mesh graphics stage or entry point mismatch"});
  const bool metal = !stages[4].empty();
  std::shared_ptr<MeshProgram> program(new MeshProgram(sampled, metal));
  program->stages_ = {std::move(stages[metal ? 4 : 0]), std::move(stages[metal ? 5 : 1]),
                      std::move(stages[2]), std::move(stages[3])};
  if (metal && (!detail::metal_stage(program->metal_vertex(), vertex) ||
                !detail::metal_stage(program->metal_fragment(), fragment) ||
                !detail::metal_mesh_bindings(program->metal_vertex(), program->metal_fragment(), sampled)))
    return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid mesh Metal source or entry point"});
  return program;
}

} // namespace cgpui
