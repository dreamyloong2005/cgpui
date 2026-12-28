#include "fixture.hpp"
#include "metal_fixture.hpp"
#include "cgpui/renderer/effect_program.hpp"
#include "../renderer-neutral/effect_fixture.hpp"

#include <algorithm>

namespace {
using namespace cgpui;

bool rejects_damage(std::vector<std::byte> data) {
  for (std::size_t i = 0; i < data.size(); ++i) {
    if (MeshProgram::load(std::span{data}.first(i))) return false;
    data[i] ^= std::byte{1};
    if (MeshProgram::load(data)) return false;
    data[i] ^= std::byte{1};
  }
  data.push_back(std::byte{});
  return !MeshProgram::load(data);
}

bool check_metal() {
  using namespace mesh_fixture;
  auto data = metal_package();
  const auto result = MeshProgram::load(data);
  if (!result || EffectProgram::load(data) || !rejects_damage(data)) return false;
  for (unsigned target : {0u, 1u, 2u, 4u, 255u}) {
    data[8] = std::byte(target);
    if (MeshProgram::load(data)) return false;
  }
  data.erase(data.begin() + 8, data.begin() + 12);
  data[4] = std::byte{1};
  if (MeshProgram::load(data)) return false;
  std::ranges::fill(data, std::byte{});
  const auto& p = **result;
  if (p.sampled() || !p.dxil_vertex().empty() || !p.dxil_fragment().empty() ||
      !p.spirv_vertex().empty() || !p.spirv_fragment().empty() ||
      p.metal_vertex() != std::string(metal_vs) + ' ' || p.metal_fragment() != std::string(metal_ps) + ' ')
    return false;
  Triangle triangle;
  auto mesh = triangle.descriptor();
  mesh.program = *result;
  return MeshPass::create(mesh).has_value();
}
} // namespace

int main() {
  using namespace cgpui;
  using namespace mesh_fixture;
  auto data = package();
  auto result = MeshProgram::load(data);
  if (!result || EffectProgram::load(data) || MeshProgram::load(effect_test::package())) return 1;
  if (!rejects_damage(data)) return 2;
  if (!(*result)->metal_vertex().empty() || !(*result)->metal_fragment().empty()) return 3;
  if (!check_metal()) return 4;
  // Valid stage checksums but wrong shader models, chunk bounds or entry point.
  for (unsigned i = 1; i <= 11; ++i)
    if (MeshProgram::load(package(i))) return 5;
  if (MeshProgram::load(metal_package(metal_ps, metal_vs)) ||
      MeshProgram::load(metal_package(std::string(metal_vs).substr(1))) ||
      MeshProgram::load(metal_package("#include <metal_stdlib>\n[[vertex]] Out other() {}")) ||
      MeshProgram::load(metal_package(metal_vs, "#include <metal_stdlib>\nfloat4 fragment_main() {}"))) return 6;
  for (char bad : {'\0', '\x80'}) {
    if (MeshProgram::load(metal_package(std::string(metal_vs) + bad)) ||
        MeshProgram::load(metal_package(metal_vs, std::string(metal_ps) + bad))) return 7;
  }
  std::ranges::fill(data, std::byte{});
  return (*result)->dxil_vertex()[11] == 0x10060 && (*result)->dxil_fragment()[11] == 0x60 &&
         (*result)->spirv_vertex()[8] == 0 && (*result)->spirv_fragment()[8] == 4 ? 0 : 8;
}
