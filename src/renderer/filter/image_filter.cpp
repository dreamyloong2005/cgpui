#include "programs_internal.hpp"
#include "../filter_submission_internal.hpp"

#include <cmath>

namespace cgpui {

Result<void> ImageFilter::support(RendererBackend backend) {
  const auto& shaders = detail::filter_programs();
  if (backend == RendererBackend::dx12 && !shaders.dx_vertex.empty() && !shaders.dx_fragment.empty())
    return {};
  if (backend == RendererBackend::vulkan && !shaders.vk_vertex.empty() && !shaders.vk_fragment.empty())
    return {};
  if (backend == RendererBackend::metal && !shaders.metal_vertex.empty() && !shaders.metal_fragment.empty())
    return {};
  return std::unexpected(Error{ErrorCode::unsupported_platform,
      "S2 image filters require a supported DX12, Vulkan or Metal backend and matching shader pack"});
}

ImageFilter::ImageFilter(std::uint32_t w, std::uint32_t h, std::span<const std::uint8_t> pixels,
                         float x, float y)
    : width(w), height(h), rgba(pixels.begin(), pixels.end()), horizontal(x), vertical(y),
      programs_(detail::filter_programs()) {}

Result<ImageFilter::Handle> ImageFilter::create(std::uint32_t width, std::uint32_t height,
    std::span<const std::uint8_t> rgba, float horizontal, float vertical) {
  const auto count = std::uint64_t{width} * height;
  if (!width || !height || width > 4096 || height > 4096 || count > detail::max_filter_pixels ||
      rgba.size() != count * 4)
    return std::unexpected(Error{ErrorCode::invalid_argument,
        "S2 requires tight RGBA8 with axes 1..4096 and at most 4194304 pixels"});
  const auto valid = [](float v) { return std::isfinite(v) && v >= 0.F && v <= 0.5F; };
  if (!valid(horizontal) || !valid(vertical))
    return std::unexpected(Error{ErrorCode::invalid_argument, "S2 side weights must be finite in [0,0.5]"});
  return Handle(new ImageFilter(width, height, rgba, horizontal, vertical));
}

std::uint64_t ImageFilter::renders() const { return renders_.load(std::memory_order_relaxed); }

} // namespace cgpui
