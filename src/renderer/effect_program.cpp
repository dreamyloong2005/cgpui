#include "cgpui/renderer/effect_program.hpp"

#include "shader_package_internal.hpp"
#include "shader_stages_internal.hpp"

namespace cgpui {
namespace {
std::string_view source(std::span<const std::uint32_t> words) {
  if (words.empty()) return {};
  return {reinterpret_cast<const char*>(words.data()), words.size_bytes()};
}

bool valid_stages(const EffectProgram& p) {
  using enum detail::ShaderStage;
  if (!p.dxil_vertex().empty() && !p.spirv_vertex().empty()) return true; // v1 container contract
  if (!p.dxil_vertex().empty())
    return detail::dxil_stage(p.dxil_vertex(), vertex) && detail::dxil_stage(p.dxil_fragment(), fragment);
  if (!p.spirv_vertex().empty())
    return detail::spirv_stage(p.spirv_vertex(), vertex) && detail::spirv_stage(p.spirv_fragment(), fragment);
  return detail::metal_stage(p.metal_vertex(), vertex) && detail::metal_stage(p.metal_fragment(), fragment);
}
} // namespace

Result<EffectHandle> EffectProgram::load(std::span<const std::byte> package) {
  std::shared_ptr<EffectProgram> program(new EffectProgram);
  if (auto ok = detail::load_shader_package(package, detail::ShaderPackage::rectangle, program->stages_); !ok)
    return std::unexpected(ok.error());
  if (!valid_stages(*program))
    return std::unexpected(Error{ErrorCode::invalid_argument, "Rectangle graphics stage or entry point mismatch"});
  return program;
}

std::span<const std::uint32_t> EffectProgram::dxil_vertex() const { return stages_[0]; }
std::span<const std::uint32_t> EffectProgram::dxil_fragment() const { return stages_[1]; }
std::span<const std::uint32_t> EffectProgram::spirv_vertex() const { return stages_[2]; }
std::span<const std::uint32_t> EffectProgram::spirv_fragment() const { return stages_[3]; }
std::string_view EffectProgram::metal_vertex() const { return source(stages_[4]); }
std::string_view EffectProgram::metal_fragment() const { return source(stages_[5]); }

} // namespace cgpui
