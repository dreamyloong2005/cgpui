#pragma once

#include "../meshes/metal_fixture.hpp"

namespace lab::graph {

// Non-executable S5 examples for CPU contract checks only.
inline constexpr auto metal_ps = "#include <metal_stdlib>\n[[fragment]] float4 fragment_main("
                                 "texture2d<float> src [[texture(0)]]) { return src.read(uint2(0)); }\n";

inline std::vector<std::byte> metal_stages(std::string vertex, std::string fragment) {
  auto bytes = mesh_fixture::metal_package(vertex, fragment);
  bytes[2] = std::byte{'G'};
  bytes[3] = std::byte{'M'};
  return bytes;
}

inline std::vector<std::byte> metal_package(bool alternate = false) {
  std::string fragment = metal_ps;
  if (alternate) fragment.insert(fragment.find(';'), ".bgra");
  return metal_stages(mesh_fixture::metal_vs, fragment);
}

} // namespace lab::graph
