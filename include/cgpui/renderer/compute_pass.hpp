#pragma once

#include "cgpui/renderer/compute_program.hpp"
#include "cgpui/renderer/renderer_backend_info.hpp"

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace cgpui {
namespace detail { struct ComputeSubmission; }

struct ComputeDescriptor {
  std::uint32_t width = 0, height = 0; // physical extent of the result image
  ComputeProgram::Handle program;
  std::span<const std::uint32_t> input;
  std::uint32_t output_count = 0; // number of uint32 accumulation slots
  std::array<std::uint32_t, 4> user{};
};

// Bounded one-dimensional map-and-accumulate. Each visible dispatch starts
// from zero. The fragment stage reads the sums on the GPU; no host readback
// or implicit dispatch occurs when creating a snapshot.
class ComputePass final {
 public:
  using Handle = std::shared_ptr<const ComputePass>;
  static constexpr std::uint32_t max_groups = 16384;
  static constexpr std::uint32_t max_inputs = 1048576;
  static constexpr std::uint32_t max_outputs = 4096;

  [[nodiscard]] static Result<void> support(RendererBackend backend);
  [[nodiscard]] static Result<Handle> create(const ComputeDescriptor& descriptor);
  ComputePass(const ComputePass&) = delete;
  ComputePass& operator=(const ComputePass&) = delete;

  const std::uint32_t width, height;
  const ComputeProgram::Handle program;
  const std::vector<std::uint32_t> input;
  const std::uint32_t output_count, groups;
  const std::array<std::uint32_t, 4> user;
  // Submitted dispatches, not the number of UI draws or completed presents.
  [[nodiscard]] std::uint64_t dispatches() const;

 private:
  friend struct detail::ComputeSubmission;
  ComputePass(const ComputeDescriptor& descriptor, std::uint32_t group_count);
  mutable std::atomic<std::uint64_t> dispatches_{0};
};

} // namespace cgpui
