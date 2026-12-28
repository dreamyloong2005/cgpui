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

// Experimental S4. Load only trusted offline-compiled CGCP packages.
// Each included target has one compute and two result visualization stages.
// v1 contains DXIL and SPIR-V. Single-target v2 returns empty views for
// omitted backends; a visible dispatch there is rejected at preparation.
class ComputeProgram final {
 public:
  using Handle = std::shared_ptr<const ComputeProgram>;
  static constexpr std::size_t max_package_bytes = 12 + 6 * (12 + 1024 * 1024);
  [[nodiscard]] static Result<Handle> load(std::span<const std::byte> package);
  ComputeProgram(const ComputeProgram&) = delete;
  ComputeProgram& operator=(const ComputeProgram&) = delete;

  [[nodiscard]] std::uint32_t group_size() const;
  [[nodiscard]] std::span<const std::uint32_t> dxil_compute() const;
  [[nodiscard]] std::span<const std::uint32_t> dxil_vertex() const;
  [[nodiscard]] std::span<const std::uint32_t> dxil_fragment() const;
  [[nodiscard]] std::span<const std::uint32_t> spirv_compute() const;
  [[nodiscard]] std::span<const std::uint32_t> spirv_vertex() const;
  [[nodiscard]] std::span<const std::uint32_t> spirv_fragment() const;
  // UTF-8 Metal source, including alignment spaces; not NUL terminated.
  [[nodiscard]] std::string_view metal_compute() const;
  [[nodiscard]] std::string_view metal_vertex() const;
  [[nodiscard]] std::string_view metal_fragment() const;

 private:
  ComputeProgram() = default;
  std::uint32_t group_size_ = 0;
  // A Metal-only v2 program uses the otherwise empty DXIL slots.
  bool metal_ = false;
  std::array<std::vector<std::uint32_t>, 6> stages_;
};

} // namespace cgpui
