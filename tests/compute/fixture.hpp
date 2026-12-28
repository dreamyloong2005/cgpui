#pragma once

#include "cgpui/renderer/compute_pass.hpp"

#include <vector>

namespace compute_fixture {

// Container-shaped CPU fixtures only. Never submitted to a device.
enum class Fault {
  none, dx_group, dx_y, dx_missing, dx_truncated, dx_offset, dx_kind,
  vk_group, vk_z, vk_entry, vk_model, vk_missing, vk_mode_id, vk_extension,
  vk_capability, vk_length, vk_duplicate, swapped_display
};

inline std::vector<std::byte> package(std::uint32_t threads = 64, Fault fault = Fault::none) {
  using enum Fault;
  std::vector<std::byte> bytes;
  auto push = [&](std::uint32_t word) {
    for (unsigned shift = 0; shift < 32; shift += 8) bytes.push_back(std::byte((word >> shift) & 255));
  };
  push(0x50434743); // CGCP
  push(1);
  push(threads);
  for (unsigned i = 1; i <= 6; ++i) {
    std::vector<std::uint32_t> data;
    if (i <= 3) {
      const unsigned kind = i == 1 ? 5 : i == 2 ? 1 : 0;
      data = {0x43425844,0,0,0,0,1,68,1,36,0x4c495844,24,(kind << 16) | 0x60,6,0x4c495844,0,0,0};
      if (i == 1 && fault != dx_missing) {
        data[6] = 132;
        data[7] = 2;
        data[8] = 40;
        data.insert(data.begin() + 9, fault == dx_offset ? UINT32_MAX - 3 : 72);
        data.insert(data.end(), {0x30565350, fault == dx_truncated ? 48u : 52u, 48, 0,0,0,0,0,0,
                                 fault == dx_kind ? 1u : 5u,0,0,threads + (fault == dx_group),
                                 fault == dx_y ? 2u : 1u,1});
      }
    } else {
      const auto model = i == 4 ? (fault == vk_model ? 0u : 5u) : i == 5 ? (fault == swapped_display ? 4u : 0u) : 4u;
      data = {0x07230203,0x00010300,0,2,0,0x20011,1,0x5000f,model,1,0x6e69616d,0};
      if (i == 4 && fault != vk_missing) {
        data.insert(data.end(), {fault == vk_mode_id ? 0x6014bu : 0x60010u,
                                 fault == vk_entry ? 2u : 1u,17,threads + (fault == vk_group),
                                 1, fault == vk_z ? 2u : 1u});
        if (fault == vk_extension) data.insert(data.end(), {0x2000a,0});
        if (fault == vk_capability) data.insert(data.end(), {0x20011,10});
        if (fault == vk_length) data.push_back(0);
        if (fault == vk_duplicate) data.insert(data.end(), {0x60010,1,17,threads,1,1});
      }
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

inline cgpui::ComputeProgram::Handle program(unsigned threads = 64) {
  return cgpui::ComputeProgram::load(package(threads)).value();
}

} // namespace compute_fixture
