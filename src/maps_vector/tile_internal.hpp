#pragma once

#include "cgpui/maps/overlay.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

namespace cgpui::maps::mvt {

using Bytes = std::span<const std::uint8_t>;
inline constexpr std::size_t max_bytes = 1U << 20;

struct Tag {
  std::string_view key;
  std::optional<std::string_view> value; // Non-string properties do not match text filters.
};

struct Item {
  std::string_view layer;
  Shape shape;
  std::vector<Tag> tags;
  // 256 px tile coordinates, including any gutter. Rings are implicitly
  // closed. Multipoint features store all their points in a single path.
  std::vector<std::vector<Point>> paths;
};

// Layer names and property strings borrow bytes, which must outlive the result.
[[nodiscard]] std::expected<std::vector<Item>, std::string> decode(Bytes bytes, std::stop_token stop);

} // namespace cgpui::maps::mvt
