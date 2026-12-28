#pragma once

#include "cgpui/core/geometry.hpp"
#include "cgpui/renderer/mesh_program.hpp"
#include "cgpui/renderer/renderer_backend_info.hpp"

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace cgpui {
namespace detail { struct MeshSubmission; struct MeshSnapshot; }
class ComputePass;
class ImageFilter;

// Byte units. One interleaved stream: float3 POSITION0, float4 COLOR0.
// Reordering and padding are permitted; overlapping attributes are not.
struct MeshLayout {
  std::uint32_t stride = 28, position_offset = 0, color_offset = 12;
  bool operator==(const MeshLayout&) const = default;
};

enum class MeshDepth { less, less_equal, always };
enum class MeshBlend { opaque, source_over };

struct MeshRange {
  std::uint32_t first_index, index_count;
};

struct MeshDescriptor {
  std::uint32_t width = 0, height = 0;
  MeshProgram::Handle program;
  MeshLayout layout;
  std::span<const float> vertices;
  std::span<const std::uint32_t> indices;
  // Ordered triangle lists, sharing one depth buffer. Empty = draw all.
  std::span<const MeshRange> ranges;
  MeshDepth depth = MeshDepth::less;
  bool depth_write = true;
  MeshBlend blend = MeshBlend::opaque;
  Color clear{}; // opaque; the shader returns straight RGBA for RGB blending
  std::array<float, 16> params{}; // four float4 values available to both stages
};

// Immutable S3 geometry. Only a compiled S5 graph can attach a producer;
// neither snapshots nor UI commands expose live attachments.
class MeshPass final {
 public:
  using Handle = std::shared_ptr<const MeshPass>;
  [[nodiscard]] static Result<void> support(RendererBackend backend);
  [[nodiscard]] static Result<Handle> create(const MeshDescriptor& desc);
  MeshPass(const MeshPass&) = delete;
  MeshPass& operator=(const MeshPass&) = delete;

  const std::uint32_t width, height;
  const MeshProgram::Handle program;
  const MeshLayout layout;
  const std::vector<float> vertices;
  const std::vector<std::uint32_t> indices;
  const std::vector<MeshRange> ranges;
  const MeshDepth depth;
  const bool depth_write;
  const MeshBlend blend;
  const Color clear;
  const std::array<float, 16> params;
  const std::shared_ptr<const ComputePass> compute_input;
  const std::shared_ptr<const ImageFilter> filter_input;
  const Handle mesh_input;
  [[nodiscard]] bool sampled() const noexcept;

  // Count submitted work, not window presentation or scanout.
  [[nodiscard]] std::uint64_t renders() const;
  [[nodiscard]] std::uint64_t reuses() const;

 private:
  friend struct detail::MeshSubmission;
  friend class RenderGraph;
  explicit MeshPass(detail::MeshSnapshot&& snapshot);
  mutable std::atomic<std::uint64_t> renders_{0}, reuses_{0};
};

} // namespace cgpui
