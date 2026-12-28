#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace cgpui::detail {

enum class ShaderStage { vertex, fragment, compute };

// For compute, verify the embedded dimensions on both targets before
// using the advertised group size to divide the input range.
bool dxil_stage(std::span<const std::uint32_t> data, ShaderStage stage, std::uint32_t threads = 0);
bool spirv_stage(std::span<const std::uint32_t> data, ShaderStage stage, std::uint32_t threads = 0);
// Check the trusted S1/S3/S4/S5 source envelope; Metal validates the actual program.
bool metal_stage(std::string_view text, ShaderStage stage, std::uint32_t threads = 0);
bool metal_mesh_bindings(std::string_view vertex, std::string_view fragment, bool sampled);

} // namespace cgpui::detail
