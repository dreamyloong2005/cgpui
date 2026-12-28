#include "cgpui/renderer/effect_program.hpp"
#include "effect_fixture.hpp"

#include <algorithm>
#include <string>

namespace {
using namespace cgpui;
using Bytes = std::vector<std::byte>;

// Minimal, non-executable fixtures. Do not use a graphics API or the package reader to build them.
void push(Bytes& out, std::uint32_t word) {
  for (unsigned shift = 0; shift != 32; shift += 8)
    out.push_back(std::byte((word >> shift) & 255));
}

Bytes payload_bytes(unsigned tag, std::string text) {
  Bytes bytes;
  const bool vertex = tag % 2 != 0;
  if (tag <= 2) {
    for (auto word : {0x43425844u, 0u, 0u, 0u, 0u, 1u, 68u, 1u, 36u, 0x4c495844u,
                      24u, vertex ? 0x10060u : 0x60u, 6u, 0x4c495844u, 0u, 0u, 0u}) push(bytes, word);
  } else if (tag <= 4) {
    for (auto word : {0x07230203u, 0x00010300u, 0u, 2u, 0u, 0x20011u, 1u,
                      0x5000fu, vertex ? 0u : 4u, 1u, 0x6e69616du, 0u}) push(bytes, word);
  } else {
    while (text.size() % 4) text.push_back(' ');
    for (unsigned char c : text) bytes.push_back(std::byte(c));
  }
  return bytes;
}

constexpr auto vs = "#include <metal_stdlib>\n[[vertex]] Out vertex_main() {}\n";
constexpr auto ps = "#include <metal_stdlib>\n[[fragment]] float4 fragment_main() {}\n";

Bytes package(unsigned target, bool swap = false, std::string vertex = vs, std::string fragment = ps) {
  Bytes bytes;
  push(bytes, 0x46454743u);
  push(bytes, 2);
  push(bytes, target);
  for (unsigned i = 0; i < 2; ++i) {
    const unsigned tag = 2 * target - 1 + i;
    const auto payload = payload_bytes(swap ? 2 * target - i : tag, bool(i) != swap ? fragment : vertex);
    push(bytes, tag);
    push(bytes, static_cast<std::uint32_t>(payload.size()));
    std::uint32_t hash = 2166136261u;
    for (auto b : payload) hash = (hash ^ std::to_integer<unsigned>(b)) * 16777619u;
    push(bytes, hash);
    bytes.insert(bytes.end(), payload.begin(), payload.end());
  }
  return bytes;
}

bool check_target(unsigned target) {
  auto bytes = package(target);
  const auto loaded = EffectProgram::load(bytes);
  if (!loaded || EffectProgram::load(package(target, true))) return false;
  for (std::size_t i = 0; i < bytes.size(); ++i) {
    if (EffectProgram::load(std::span{bytes}.first(i))) return false;
    bytes[i] ^= std::byte{1};
    if (EffectProgram::load(bytes)) return false;
    bytes[i] ^= std::byte{1};
  }
  for (unsigned other : {0u, 1u, 2u, 3u, 4u, 255u}) {
    if (other == target) continue;
    bytes[8] = std::byte(other);
    if (EffectProgram::load(bytes)) return false;
  }
  bytes[8] = std::byte(target);
  bytes.push_back(std::byte{});
  if (EffectProgram::load(bytes)) return false;
  std::ranges::fill(bytes, std::byte{});
  const auto& p = **loaded;
  if (p.dxil_vertex().empty() != (target != 1) || p.dxil_fragment().empty() != (target != 1) ||
      p.spirv_vertex().empty() != (target != 2) || p.spirv_fragment().empty() != (target != 2) ||
      p.metal_vertex().empty() != (target != 3) || p.metal_fragment().empty() != (target != 3)) return false;
  if (target == 1) return p.dxil_vertex()[11] == 0x10060 && p.dxil_fragment()[11] == 0x60;
  if (target == 2) return p.spirv_vertex()[8] == 0 && p.spirv_fragment()[8] == 4;
  return p.metal_vertex().starts_with(vs) && p.metal_fragment().starts_with(ps);
}
} // namespace

int main() {
  using cgpui::EffectProgram;
  const auto dual = EffectProgram::load(effect_test::package());
  if (!dual || !(*dual)->metal_vertex().empty() || !(*dual)->metal_fragment().empty()) return 1;
  for (unsigned target : {1u, 2u, 3u})
    if (!check_target(target)) return 2;
  const auto invalid = [](const std::string& text) {
    return !EffectProgram::load(package(3, false, std::string(vs) + text)) &&
           !EffectProgram::load(package(3, false, vs, std::string(ps) + text));
  };
  if (!invalid(std::string(1, '\0')) || !invalid("\x80") || !invalid("\xc0\x80") ||
      !invalid("\xed\xa0\x80") || !invalid("\xf4\x90\x80\x80")) return 3;
  if (!EffectProgram::load(package(3, false, std::string(vs) + "// \xe5\x9b\xbe"))) return 4;
  if (EffectProgram::load(package(3, false, std::string(vs).substr(1))) ||
      EffectProgram::load(package(3, false, "#include <metal_stdlib>\n[[vertex]] Out other() {}")) ||
      EffectProgram::load(package(3, false, vs, "#include <metal_stdlib>\nfloat4 fragment_main() {}"))) return 5;
  return 0;
}
