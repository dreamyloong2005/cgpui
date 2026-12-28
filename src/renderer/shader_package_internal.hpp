#pragma once

#include "cgpui/core/error.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace cgpui::detail {

enum class ShaderPackage { rectangle, mesh, compute, graph_mesh };

// Callers supply fresh, empty stage slots and publish only on success.
// v1 requires DXIL and SPIR-V. v2 keeps one complete [CS,] VS, PS
// group with its original tags. Rectangles and both mesh formats accept
// Metal source (slots 5 and 6), compute accepts slots 7, 8 and 9.
// Omitted target slots remain empty.
// Return the thread group size, or zero for packages without compute.
Result<std::uint32_t> load_shader_package(std::span<const std::byte> package, ShaderPackage kind,
                                        std::span<std::vector<std::uint32_t>> stages);

} // namespace cgpui::detail
