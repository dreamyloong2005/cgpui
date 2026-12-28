#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace mesh_fixture {

// CPU-only envelope fixtures. Both UTF-8 sources need one byte of padding.
inline constexpr auto metal_vs = "#include <metal_stdlib>\n[[vertex]] Out vertex_main() {}\n// \xe5\x9b\xbe\n";
inline constexpr auto metal_ps = "#include <metal_stdlib>\n[[fragment]] float4 fragment_main() {}\n";

inline std::vector<std::byte> metal_package(std::string vertex = metal_vs, std::string fragment = metal_ps) {
  std::vector<std::byte> bytes;
  const auto push = [&](std::uint32_t word) {
    for (unsigned shift = 0; shift < 32; shift += 8) bytes.push_back(std::byte((word >> shift) & 255));
  };
  push(0x504d4743); // CGMP
  push(2);
  push(3);
  const auto stage = [&](unsigned tag, std::string& source) {
    while (source.size() % 4) source.push_back(' ');
    push(tag);
    push(static_cast<std::uint32_t>(source.size()));
    std::uint32_t checksum = 2166136261u;
    for (unsigned char c : source) checksum = (checksum ^ c) * 16777619u;
    push(checksum);
    for (unsigned char c : source) bytes.push_back(std::byte(c));
  };
  stage(5, vertex);
  stage(6, fragment);
  return bytes;
}

} // namespace mesh_fixture
