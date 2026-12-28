#pragma once

#include "cgpui/renderer/image_filter.hpp"

#include <cstddef>
#include <string_view>

namespace cgpui::detail {

inline constexpr std::size_t max_frame_filters = 4;
inline constexpr std::uint64_t max_filter_pixels = 4ull * 1024 * 1024;

struct FilterPrograms {
  std::span<const std::uint8_t> dx_vertex, dx_fragment;
  std::span<const std::uint32_t> vk_vertex, vk_fragment;
  std::string_view metal_vertex, metal_fragment;
};

struct FilterConstants {
  float inverse_width, inverse_height, side;
  std::uint32_t vertical;
};
static_assert(sizeof(FilterConstants) == 16);
static_assert(offsetof(FilterConstants, side) == 8);
static_assert(offsetof(FilterConstants, vertical) == 12);

struct FilterSubmission {
  static const FilterPrograms& programs(const ImageFilter& filter) noexcept;
  static FilterConstants constants(const ImageFilter& filter, bool vertical) noexcept;
  static void record_render(const ImageFilter& filter) noexcept;
};

} // namespace cgpui::detail
