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

// Experimental S3. Only load trusted, offline-compiled CGMP packages.
// Container checks detect damage; they do not make arbitrary shaders safe.
class MeshProgram final {
 public:
  using Handle = std::shared_ptr<const MeshProgram>;
  static constexpr std::size_t max_package_bytes = 8 + 4 * (12 + 1024 * 1024);
  [[nodiscard]] static Result<Handle> load(std::span<const std::byte> package);
  [[nodiscard]] bool sampled() const noexcept;
  MeshProgram(const MeshProgram&) = delete;
  MeshProgram& operator=(const MeshProgram&) = delete;

  // v1 contains DXIL and SPIR-V; v2 contains exactly one target.
  // Missing targets expose empty views and cannot render a visible pass.
  [[nodiscard]] std::span<const std::uint32_t> dxil_vertex() const;
  [[nodiscard]] std::span<const std::uint32_t> dxil_fragment() const;
  [[nodiscard]] std::span<const std::uint32_t> spirv_vertex() const;
  [[nodiscard]] std::span<const std::uint32_t> spirv_fragment() const;
  // UTF-8 Metal source, including alignment spaces; not NUL terminated.
  [[nodiscard]] std::string_view metal_vertex() const;
  [[nodiscard]] std::string_view metal_fragment() const;

 private:
  friend class RenderGraph;
  MeshProgram(bool sampled, bool metal);
  static Result<Handle> load_impl(std::span<const std::byte> package, bool sampled);
  const bool sampled_, metal_;
  // Metal is single-target only and reuses the otherwise empty DXIL pair.
  std::array<std::vector<std::uint32_t>, 4> stages_;
};

} // namespace cgpui
