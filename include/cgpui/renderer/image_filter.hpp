#pragma once

#include "cgpui/core/error.hpp"
#include "cgpui/renderer/renderer_backend_info.hpp"

#include <atomic>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace cgpui {
namespace detail {
struct FilterPrograms;
struct FilterSubmission;
}

// Experimental S2 producer. Input is tight, straight-alpha RGBA8 UNORM.
// Each axis uses nearest clamped taps [side, 1 - 2*side, side]. Only the
// final image is exposed to UI sampling; no attachment can alias the input.
class ImageFilter final {
 public:
  using Handle = std::shared_ptr<const ImageFilter>;

  // Backend coverage, not a promise that a particular allocation will fit.
  [[nodiscard]] static Result<void> support(RendererBackend backend);
  [[nodiscard]] static Result<Handle> create(std::uint32_t width, std::uint32_t height,
      std::span<const std::uint8_t> rgba, float horizontal = 0.25F, float vertical = 0.25F);
  ImageFilter(const ImageFilter&) = delete;
  ImageFilter& operator=(const ImageFilter&) = delete;

  const std::uint32_t width, height;
  const std::vector<std::uint8_t> rgba;
  const float horizontal, vertical;
  // Submitted pairs of passes, not paint calls or proof of display.
  [[nodiscard]] std::uint64_t renders() const;

 private:
  friend struct detail::FilterSubmission;
  ImageFilter(std::uint32_t w, std::uint32_t h, std::span<const std::uint8_t> pixels,
              float x, float y);
  const detail::FilterPrograms& programs_;
  mutable std::atomic<std::uint64_t> renders_{0};
};

} // namespace cgpui
