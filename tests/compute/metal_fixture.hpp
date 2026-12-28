#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace compute_fixture {

// CPU-only placeholder stages. The native ABI test supplies all three
// trusted sources explicitly; never submit the placeholders to a GPU.
inline constexpr auto metal_vs = "#include <metal_stdlib>\n[[vertex]] Out vertex_main() {}\n";
inline constexpr auto metal_ps = "#include <metal_stdlib>\n[[fragment]] float4 fragment_main() {}\n";

inline std::string metal_kernel(unsigned threads) {
  return "#include <metal_stdlib>\n[[kernel]] void compute_main_" + std::to_string(threads) + "() {}\n// \xe5\x9b\xbe\n";
}

inline std::vector<std::byte> metal_package(unsigned threads, std::string kernel,
                                           std::string vertex = metal_vs, std::string fragment = metal_ps) {
  std::vector<std::byte> bytes;
  const auto push = [&](std::uint32_t word) {
    for (unsigned shift = 0; shift < 32; shift += 8) bytes.push_back(std::byte((word >> shift) & 255));
  };
  push(0x50434743); // CGCP
  push(2);
  push(threads);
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
  stage(7, kernel);
  stage(8, vertex);
  stage(9, fragment);
  return bytes;
}

inline std::vector<std::byte> metal_package(unsigned threads = 64) {
  return metal_package(threads, metal_kernel(threads));
}

} // namespace compute_fixture
