#include "shader_package_internal.hpp"

#include <bit>
#include <cstring>

namespace cgpui::detail {
namespace {
std::uint32_t word(std::span<const std::byte> data, std::size_t offset) {
  std::uint32_t value;
  std::memcpy(&value, data.data() + offset, sizeof(value));
  if constexpr (std::endian::native == std::endian::big) return std::byteswap(value);
  return value;
}

std::uint32_t checksum(std::span<const std::byte> data) {
  std::uint32_t value = 2166136261u;
  for (auto b : data) value = (value ^ std::to_integer<unsigned>(b)) * 16777619u;
  return value;
}

std::unexpected<Error> invalid(const char* text) {
  return std::unexpected(Error{ErrorCode::invalid_argument, text});
}
} // namespace

Result<std::uint32_t> load_shader_package(std::span<const std::byte> package, ShaderPackage kind,
                                        std::span<std::vector<std::uint32_t>> stages) {
  const bool effect = kind == ShaderPackage::rectangle;
  const bool compute = kind == ShaderPackage::compute;
  const auto* magic = effect ? "CGEF" : compute ? "CGCP" : kind == ShaderPackage::graph_mesh ? "CGGM" : "CGMP";
  const unsigned header = compute ? 12 : 8;
  const std::size_t count = compute ? 3 : 2;
  // Even a targeted package with the extra target word is smaller than
  // the v1 maximum. The third target never extends this bound.
  if (stages.size() != 3 * count || package.size() < header ||
      package.size() > header + 2 * count * (12 + 1024 * 1024) ||
      std::memcmp(package.data(), magic, 4))
    return invalid(effect ? "Invalid effect header or ABI" : "Invalid shader package header or ABI");
  const auto version = word(package, 4);
  if (version != 1 && version != 2)
    return invalid(effect ? "Invalid effect header or ABI" : "Invalid shader package header or ABI");
  const auto threads = compute ? word(package, 8) : 0;
  if (compute && threads != 32 && threads != 64 && threads != 128)
    return invalid("S4 expects 32, 64 or 128 threads per group");
  package = package.subspan(header);
  std::size_t first = 0, end = 2 * count;
  if (version == 2) {
    if (package.size() < 4) return invalid("Missing shader target");
    const auto target = word(package, 0);
    if (target != 1 && target != 2 && target != 3) return invalid("Invalid shader target");
    first = (target - 1) * count;
    end = first + count;
    package = package.subspan(4);
  }
  for (auto i = first; i < end; ++i) {
    if (package.size() < 12 || word(package, 0) != i + 1)
      return invalid(effect ? "Missing or out-of-order effect stage" : "Missing or out-of-order shader stage");
    const auto size = word(package, 4);
    const auto expected = word(package, 8);
    package = package.subspan(12);
    if (size < 32 || size > 1024 * 1024 || size % 4 || size > package.size())
      return invalid(effect ? "Invalid effect stage length" : "Invalid shader stage length");
    const auto data = package.first(size);
    if (checksum(data) != expected)
      return invalid(effect ? "Effect stage checksum mismatch" : "Shader stage checksum mismatch");
    if (i < count) {
      if (std::memcmp(data.data(), "DXBC", 4) || word(data, 24) != size)
        return invalid("Invalid DXIL container");
    } else if (i < 2 * count && (word(data, 0) != 0x07230203 || word(data, 4) != 0x00010300)) {
      return invalid("Expected SPIR-V 1.3");
    }
    auto& stage = stages[i];
    stage.resize(size / 4);
    std::memcpy(stage.data(), data.data(), size);
    package = package.subspan(size);
  }
  if (!package.empty()) return invalid(effect ? "Trailing effect data" : "Trailing shader package data");
  return threads;
}

} // namespace cgpui::detail
