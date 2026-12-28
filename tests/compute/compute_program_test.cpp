#include "fixture.hpp"
#include "metal_fixture.hpp"
#include "cgpui/renderer/effect_program.hpp"
#include "cgpui/renderer/mesh_program.hpp"
#include "../renderer-neutral/effect_fixture.hpp"
#include "../meshes/fixture.hpp"

#include <algorithm>

namespace {
using namespace cgpui;
using namespace compute_fixture;

bool rejects_damage(std::vector<std::byte> data) {
  for (std::size_t i = 0; i < data.size(); ++i) {
    if (ComputeProgram::load(std::span{data}.first(i))) return false;
    data[i] ^= std::byte{1};
    if (ComputeProgram::load(data)) return false;
    data[i] ^= std::byte{1};
  }
  data.push_back(std::byte{});
  return !ComputeProgram::load(data);
}

bool check_metal(unsigned threads) {
  auto data = metal_package(threads);
  const auto result = ComputeProgram::load(data);
  if (!result || !rejects_damage(data) || EffectProgram::load(data)) return false;
  for (unsigned group : {32u, 64u, 128u}) {
    if (group == threads) continue;
    data[8] = std::byte(group);
    if (ComputeProgram::load(data)) return false;
  }
  data[8] = std::byte(threads);
  for (unsigned target : {0u, 1u, 2u, 4u, 255u}) {
    data[12] = std::byte(target);
    if (ComputeProgram::load(data)) return false;
  }
  data.erase(data.begin() + 12, data.begin() + 16);
  data[4] = std::byte{1};
  if (ComputeProgram::load(data)) return false;
  std::ranges::fill(data, std::byte{});
  const auto& p = **result;
  const auto padded = [](std::string text) {
    text.resize((text.size() + 3) / 4 * 4, ' ');
    return text;
  };
  return p.group_size() == threads &&
         p.dxil_compute().empty() && p.dxil_vertex().empty() && p.dxil_fragment().empty() &&
         p.spirv_compute().empty() && p.spirv_vertex().empty() && p.spirv_fragment().empty() &&
         p.metal_compute() == padded(metal_kernel(threads)) &&
         p.metal_vertex() == padded(metal_vs) && p.metal_fragment() == padded(metal_ps);
}
} // namespace

int main() {
  using namespace cgpui;
  using namespace compute_fixture;
  using enum Fault;
  for (unsigned size : {32, 64, 128}) {
    auto data = package(size);
    const auto result = ComputeProgram::load(data);
    if (!result || (*result)->group_size() != size) return 1;
    if (!rejects_damage(data)) return 2;
    if (!check_metal(size)) return 3;
    if (!(*result)->metal_compute().empty() || !(*result)->metal_vertex().empty() ||
        !(*result)->metal_fragment().empty()) return 4;
    std::ranges::fill(data, std::byte{});
    if ((*result)->dxil_compute()[12] >> 16 != 5 || (*result)->dxil_vertex()[11] >> 16 != 1 ||
        (*result)->dxil_fragment()[11] >> 16 != 0 || (*result)->spirv_compute()[8] != 5 ||
        (*result)->spirv_vertex()[8] != 0 || (*result)->spirv_fragment()[8] != 4) return 5;
  }
  for (auto fault : {dx_group, dx_y, dx_missing, dx_truncated, dx_offset, dx_kind, vk_group, vk_z,
                     vk_entry, vk_model, vk_missing, vk_mode_id, vk_extension, vk_capability, vk_length,
                     vk_duplicate, swapped_display})
    if (ComputeProgram::load(package(64, fault))) return 6;
  for (auto size : {0u, 1u, 63u, 96u, 256u, UINT32_MAX})
    if (ComputeProgram::load(package(size)) || ComputeProgram::load(metal_package(size))) return 7;
  auto mismatch = package();
  mismatch[8] = std::byte{32};
  if (ComputeProgram::load(mismatch)) return 8;
  if (EffectProgram::load(package()) || ComputeProgram::load(effect_test::package()) ||
      ComputeProgram::load(mesh_fixture::package())) return 9;
  const auto kernel = metal_kernel(64);
  if (ComputeProgram::load(metal_package(64, kernel, metal_ps, metal_vs)) ||
      ComputeProgram::load(metal_package(64, metal_vs, kernel)) ||
      ComputeProgram::load(metal_package(64, kernel.substr(1))) ||
      ComputeProgram::load(metal_package(64, metal_kernel(640))) ||
      ComputeProgram::load(metal_package(64, "#include <metal_stdlib>\nvoid compute_main_64() {} [[kernel]]")) ||
      ComputeProgram::load(metal_package(64, kernel + "[[kernel]] void compute_main_32() {}"))) return 10;
  for (char bad : {'\0', '\x80'}) {
    if (ComputeProgram::load(metal_package(64, kernel + bad)) ||
        ComputeProgram::load(metal_package(64, kernel, std::string(metal_vs) + bad)) ||
        ComputeProgram::load(metal_package(64, kernel, metal_vs, std::string(metal_ps) + bad))) return 11;
  }
  return 0;
}
