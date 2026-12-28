#include "shader_stages_internal.hpp"

#include "cgpui/core/utf8.hpp"

namespace cgpui::detail {
namespace {
using Words = std::span<const std::uint32_t>;

// PSVRuntimeInfo2 is the first version containing NumThreadsX/Y/Z.
// Offsets include the part header and the runtime-info size word.
bool thread_dimensions(Words chunk, std::uint32_t threads) {
  if (chunk[1] < 52 || chunk[2] < 48 || chunk[2] > chunk[1] - 4 || chunk[2] % 4) return false;
  return (chunk[9] & 255) == 5 && chunk[12] == threads && chunk[13] == 1 && chunk[14] == 1;
}
} // namespace

bool dxil_stage(Words data, ShaderStage stage, std::uint32_t threads) {
  if (data.size() < 8) return false;
  const auto count = data[7];
  if (!count || count > data.size() - 8) return false;
  const bool compute = stage == ShaderStage::compute;
  const unsigned kind = compute ? 5 : stage == ShaderStage::vertex ? 1 : 0;
  bool found = false, dimensions = false;
  for (auto offset : data.subspan(8, count)) {
    if (offset % 4 || offset / 4 < 8 + count || offset / 4 > data.size() - 2) return false;
    const auto chunk = data.subspan(offset / 4);
    if (chunk[1] > chunk.size_bytes() - 8) return false;
    if (chunk[0] == 0x30494653 && (chunk[1] != 8 || chunk[2] || chunk[3])) return false; // SFI0
    if (compute && chunk[0] == 0x30565350) { // PSV0
      if (dimensions || !thread_dimensions(chunk, threads)) return false;
      dimensions = true;
    }
    if (chunk[0] != 0x4c495844) continue; // DXIL
    if (found || chunk[1] < 24 || chunk[2] >> 16 != kind || chunk[4] != 0x4c495844) return false;
    found = true;
  }
  return found && (!compute || dimensions);
}

bool spirv_stage(Words data, ShaderStage stage, std::uint32_t threads) {
  if (data.size() < 5) return false;
  const bool compute = stage == ShaderStage::compute;
  const unsigned model = compute ? 5 : stage == ShaderStage::vertex ? 0 : 4;
  std::uint32_t entry = 0;
  bool shader = false, dimensions = false;
  for (auto code = data.subspan(5); !code.empty();) {
    const auto length = code.front() >> 16;
    if (!length || length > code.size()) return false;
    const auto opcode = code.front() & 0xffff;
    if (opcode == 10) return false; // OpExtension
    if (opcode == 17) { // OpCapability Shader
      if (length != 2 || code[1] != 1) return false;
      shader = true;
    }
    if (opcode == 15) { // OpEntryPoint
      if (entry || length < 5 || code[1] != model || !code[2] || code[2] >= data[3] ||
          code[3] != 0x6e69616d || code[4] != 0) return false; // "main"
      entry = code[2];
    }
    if (compute && opcode == 331) return false; // OpExecutionModeId is not a literal size.
    if (compute && opcode == 16) { // OpExecutionMode LocalSize
      if (!entry || dimensions || length != 6 || code[1] != entry || code[2] != 17 ||
          code[3] != threads || code[4] != 1 || code[5] != 1) return false;
      dimensions = true;
    }
    code = code.subspan(length);
  }
  return shader && entry && (!compute || dimensions);
}

bool metal_stage(std::string_view text, ShaderStage stage, std::uint32_t threads) {
  if (!text.starts_with("#include <metal_stdlib>") || text.contains('\0') || !utf8::valid(text)) return false;
  if (stage == ShaderStage::compute) {
    // The S4 wrapper names the kernel for its dispatch width. Metal sets
    // that width when encoding the dispatch, not in the source itself.
    constexpr std::string_view kernel = "[[kernel]]";
    const auto pos = text.find(kernel);
    if (pos == text.npos) return false;
    const auto declaration = text.substr(pos + kernel.size());
    const auto paren = declaration.find('(');
    if (paren == text.npos || declaration.contains(kernel)) return false;
    const auto entry = declaration.substr(0, paren + 1);
    return (threads == 32 && entry.ends_with(" compute_main_32(")) ||
           (threads == 64 && entry.ends_with(" compute_main_64(")) ||
           (threads == 128 && entry.ends_with(" compute_main_128("));
  }
  const bool vertex = stage == ShaderStage::vertex;
  const std::string_view attribute = vertex ? "[[vertex]]" : "[[fragment]]";
  const auto pos = text.find(attribute);
  return pos != text.npos &&
         text.find(vertex ? " vertex_main(" : " fragment_main(", pos + attribute.size()) != text.npos;
}

// S3 and S5 share the entry names. A changed package magic must not turn
// one into the other. Check the offline wrapper's emitted binding markers.
bool metal_mesh_bindings(std::string_view vertex, std::string_view fragment, bool sampled) {
  if (vertex.contains("[[texture(") || vertex.contains("[[sampler(") || fragment.contains("[[sampler("))
    return false;
  const auto pos = fragment.find("[[texture(");
  if (!sampled) return pos == fragment.npos;
  return pos != fragment.npos && fragment.substr(pos).starts_with("[[texture(0)]]") &&
         fragment.find("[[texture(", pos + 1) == fragment.npos && fragment.contains(".read(");
}

} // namespace cgpui::detail
