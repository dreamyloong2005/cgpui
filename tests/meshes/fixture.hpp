#pragma once

#include "cgpui/renderer/mesh_pass.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace mesh_fixture {

// Minimal envelopes solely for CPU validation. Never submit to a device.
inline std::vector<std::byte> package(unsigned wrong_stage = 0) {
  std::vector<std::byte> bytes;
  auto push = [&](std::uint32_t word) {
    for (unsigned shift = 0; shift < 32; shift += 8) bytes.push_back(std::byte((word >> shift) & 255));
  };
  push(0x504d4743);
  push(1);
  for (unsigned i = 1; i <= 4; ++i) {
    const bool vertex = (i % 2 != 0) != (wrong_stage == i);
    std::vector<std::uint32_t> data;
    if (i <= 2)
      data = {0x43425844,0,0,0,0,1,68,1,36,0x4c495844,24,vertex ? 0x10060u : 0x60u,6,0x4c495844,0,0,0};
    else
      data = {0x07230203,0x00010300,0,2,0,0x20011,1,0x5000f,vertex ? 0u : 4u,1,0x6e69616d,0};
    if (wrong_stage == 5 && i == 1) data[8] = UINT32_MAX - 3;
    if (wrong_stage == 6 && i == 4) data[5] = 0;
    if (wrong_stage == 7 && i == 3) data[10] = 0;
    if (wrong_stage == 8 && i == 4) data[6] = 10; // Float64
    if (wrong_stage == 9 && i == 3) data[5] = 0x2000a; // extension
    if (wrong_stage == 10 && i == 4) data[5] = 0x20000; // missing capability
    if (wrong_stage == 11 && i == 2) {
      data[6] = 88;
      data[7] = 2;
      data[8] = 40;
      data.insert(data.begin() + 9, 72);
      data.insert(data.end(), {0x30494653, 8, 0x8000, 0}); // SFI0 Int64
    }
    push(i);
    push(static_cast<std::uint32_t>(data.size() * 4));
    std::uint32_t checksum = 2166136261u;
    for (auto word : data)
      for (unsigned shift = 0; shift < 32; shift += 8)
        checksum = (checksum ^ ((word >> shift) & 255)) * 16777619u;
    push(checksum);
    for (auto word : data) push(word);
  }
  return bytes;
}

struct Triangle {
  std::array<float, 21> vertices{-1,-1,0,1,0,0,1, 0,1,0,0,1,0,1, 1,-1,0,0,0,1,1};
  std::array<std::uint32_t, 3> indices{0, 1, 2};
  cgpui::MeshDescriptor descriptor() const {
    return {.width = 48, .height = 32, .program = cgpui::MeshProgram::load(package()).value(),
            .vertices = vertices, .indices = indices};
  }
};
} // namespace mesh_fixture
