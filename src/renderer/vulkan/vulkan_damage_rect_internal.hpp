#pragma once

#include "vulkan_platform_internal.hpp"

namespace cgpui {

// Pixel rectangles have exclusive right/bottom edges. Empty means no pixels.
[[nodiscard]] VkRect2D vulkan_intersect_damage(VkRect2D a, VkRect2D b) noexcept;
[[nodiscard]] VkRect2D vulkan_cover_damage(VkRect2D a, VkRect2D b) noexcept;

} // namespace cgpui
