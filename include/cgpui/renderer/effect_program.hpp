#pragma once

#include "cgpui/core/error.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace cgpui {

// S1 packages are compiled offline from trusted application sources. The
// envelope guards against truncation/corruption; it is not a shader sandbox.
class EffectProgram;
using EffectHandle = std::shared_ptr<const EffectProgram>;

class EffectProgram final {
 public:
  static constexpr std::size_t max_package_bytes = 8 + 4 * (12 + 1024 * 1024);
  [[nodiscard]] static Result<EffectHandle> load(std::span<const std::byte> package);
  // A missing target has two empty views. All views borrow the immutable program.
  [[nodiscard]] std::span<const std::uint32_t> dxil_vertex() const;
  [[nodiscard]] std::span<const std::uint32_t> dxil_fragment() const;
  [[nodiscard]] std::span<const std::uint32_t> spirv_vertex() const;
  [[nodiscard]] std::span<const std::uint32_t> spirv_fragment() const;
  // UTF-8 Metal source, including alignment spaces; not NUL terminated.
  [[nodiscard]] std::string_view metal_vertex() const;
  [[nodiscard]] std::string_view metal_fragment() const;

 private:
  EffectProgram() = default;
  std::array<std::vector<std::uint32_t>, 6> stages_;
};

struct alignas(16) ShaderParams {
  std::array<std::array<float, 4>, 8> v{};
};
static_assert(sizeof(ShaderParams) == 128);

} // namespace cgpui
