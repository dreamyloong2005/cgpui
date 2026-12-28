#pragma once

#include "cgpui/media/byte_range.hpp"

namespace cgpui::media::byte_range {

inline constexpr std::size_t window_bytes = 64 * 1024;

Result<void> validate(const RangeGrant& grant, std::stop_token stop);
Result<void> fetch(const RangeGrant& grant, std::uint64_t first, std::span<std::uint8_t> destination,
                   std::stop_token stop);

} // namespace cgpui::media::byte_range
