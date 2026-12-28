#include "fixture.hpp"
#include "metal_fixture.hpp"
#include "../renderer-neutral/effect_fixture.hpp"
#include "cgpui/renderer/effect_program.hpp"

#include <algorithm>
#include <span>

namespace {
using namespace cgpui;
using Bytes = std::vector<std::byte>;

// Slice known CPU fixtures independently of the production reader. Keep
// the original tags (particularly SPIR-V), lengths, checksums and bodies.
std::size_t next(const Bytes& data, std::size_t pos) {
  std::uint32_t length = 0;
  for (unsigned i = 0; i < 4; ++i)
    length |= std::to_integer<std::uint32_t>(data.at(pos + 4 + i)) << (8 * i);
  return pos + 12 + length;
}

Bytes targeted(const Bytes& dual, unsigned target) {
  if (target == 3) return lab::graph::metal_package();
  const bool compute = dual[2] == std::byte{'C'}; // CGCP vs CGMP / CGGM
  const unsigned header = compute ? 12 : 8;
  std::size_t split = header;
  for (unsigned i = 0; i < (compute ? 3u : 2u); ++i) split = next(dual, split);
  Bytes result(dual.begin(), dual.begin() + header);
  result[4] = std::byte{2};
  result.insert(result.end(), {std::byte(target), {}, {}, {}});
  const auto first = target == 1 ? header : split;
  const auto last = target == 1 ? split : dual.size();
  result.insert(result.end(), dual.begin() + first, dual.begin() + last);
  return result;
}

bool stages(const auto& full, const auto& single, unsigned target) {
  const auto kept = [](auto original, auto actual, bool present) {
    return !original.empty() && (present ? std::ranges::equal(original, actual) : actual.empty());
  };
  if constexpr (requires { full.group_size(); }) {
    if (single.group_size() != full.group_size() ||
        !full.metal_compute().empty() || !single.metal_compute().empty() ||
        !kept(full.dxil_compute(), single.dxil_compute(), target == 1) ||
        !kept(full.spirv_compute(), single.spirv_compute(), target == 2)) return false;
  } else if (single.sampled() != full.sampled()) return false;
  if (!full.metal_vertex().empty() || !full.metal_fragment().empty()) return false;
  if (target == 3) {
    if (!single.metal_vertex().starts_with(mesh_fixture::metal_vs) ||
        !single.metal_fragment().starts_with(lab::graph::metal_ps)) return false;
  } else if (!single.metal_vertex().empty() || !single.metal_fragment().empty()) return false;
  return kept(full.dxil_vertex(), single.dxil_vertex(), target == 1) &&
         kept(full.dxil_fragment(), single.dxil_fragment(), target == 1) &&
         kept(full.spirv_vertex(), single.spirv_vertex(), target == 2) &&
         kept(full.spirv_fragment(), single.spirv_fragment(), target == 2);
}

int verify(const Bytes& dual, auto load, unsigned target) {
  const auto full = load(dual);
  const auto single = targeted(dual, target);
  auto bytes = single;
  const auto program = load(bytes);
  CHECK(full && program);
  std::ranges::fill(bytes, std::byte{});
  CHECK(stages(**full, **program, target));
  const unsigned header = dual[2] == std::byte{'C'} ? 12 : 8;
  for (const auto& valid : {dual, single}) {
    bytes = valid;
    for (std::size_t i = 0; i < bytes.size(); ++i) {
      CHECK(!load(std::span{bytes}.first(i)));
      bytes[i] ^= std::byte{1};
      CHECK(!load(bytes));
      bytes[i] ^= std::byte{1};
    }
    bytes.push_back(std::byte{});
    CHECK(!load(bytes));
  }
  for (unsigned invalid : {0u, 1u, 2u, 3u, 4u, 255u}) {
    if (invalid == target) continue;
    bytes = single;
    bytes[header] = std::byte(invalid);
    CHECK(lab::graph::rejects(load(bytes), ""));
  }
  // A single backend is not valid v1; two complete backends are not valid v2.
  bytes = single;
  bytes.erase(bytes.begin() + header, bytes.begin() + header + 4);
  bytes[4] = std::byte{1};
  CHECK(!load(bytes));
  bytes = single;
  bytes.resize(header + 4);
  bytes.insert(bytes.end(), dual.begin() + header, dual.end());
  CHECK(!load(bytes));
  // Duplicate a tag, then swap vertex/fragment payloads with checksums
  // intact and tags restored. Neither stage order nor model is optional.
  bytes = single;
  const auto vs = header == 12 ? next(bytes, header + 4) : header + 4;
  const auto ps = next(bytes, vs);
  bytes[ps] = bytes[vs];
  CHECK(!load(bytes));
  bytes = single;
  std::rotate(bytes.begin() + vs, bytes.begin() + ps, bytes.end());
  std::swap(bytes[vs], bytes[next(bytes, vs)]);
  CHECK(!load(bytes));
  return 0;
}
} // namespace

int main() {
  using namespace cgpui;
  using enum compute_fixture::Fault;
  CHECK(EffectProgram::load(effect_test::package()));
  auto metal = mesh_fixture::metal_package();
  CHECK(MeshProgram::load(metal) && !RenderGraph::load_mesh(metal));
  metal = lab::graph::metal_package();
  const auto graph = RenderGraph::load_mesh(metal);
  CHECK(graph && (*graph)->sampled() && !MeshProgram::load(metal));
  CHECK(!verify(lab::graph::package(), RenderGraph::load_mesh, 3));
  const std::string vs = mesh_fixture::metal_vs, ps = lab::graph::metal_ps;
  CHECK(!MeshProgram::load(mesh_fixture::metal_package(vs, ps)));
  CHECK(!RenderGraph::load_mesh(lab::graph::metal_stages(vs, mesh_fixture::metal_ps)));
  CHECK(!RenderGraph::load_mesh(lab::graph::metal_stages(vs + "[[texture(0)]]", ps)));
  for (const auto& bad : {ps + "[[sampler(0)]]", ps + "[[texture(1)]]", ps.substr(0, ps.find(".read(")),
                          std::string(ps).replace(ps.find("texture(0)"), 10, "texture(1)")})
    CHECK(!RenderGraph::load_mesh(lab::graph::metal_stages(vs, bad)));
  for (unsigned target : {1u, 2u}) {
    CHECK(!EffectProgram::load(targeted(effect_test::package(), target)));
    CHECK(!verify(mesh_fixture::package(), MeshProgram::load, target));
    CHECK(!verify(lab::graph::package(), RenderGraph::load_mesh, target));
    CHECK(!MeshProgram::load(targeted(lab::graph::package(), target)));
    CHECK(!RenderGraph::load_mesh(targeted(mesh_fixture::package(), target)));
    for (unsigned threads : {32u, 64u, 128u})
      CHECK(!verify(compute_fixture::package(threads), ComputeProgram::load, target));
    for (unsigned threads : {0u, 96u, 256u})
      CHECK(!ComputeProgram::load(targeted(compute_fixture::package(threads), target)));
    for (auto fault : {target == 1 ? dx_group : vk_group, target == 1 ? dx_y : vk_z,
                       target == 1 ? dx_kind : vk_model, target == 1 ? dx_missing : vk_missing})
      CHECK(!ComputeProgram::load(targeted(compute_fixture::package(64, fault), target)));
  }
  return 0;
}
