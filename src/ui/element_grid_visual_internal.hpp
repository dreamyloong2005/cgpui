#pragma once

#include "cgpui/core/geometry.hpp"

#include <optional>

namespace cgpui {
class StyledElement;

namespace grid_detail {
[[nodiscard]] std::optional<Rect> border_bounds(const StyledElement& element, bool grid_item);
[[nodiscard]] std::optional<Rect> padding_bounds(const StyledElement& element, std::optional<Rect> border);
[[nodiscard]] std::optional<Rect> containment_clip(const StyledElement& element, std::optional<Rect> bounds);
} // namespace grid_detail
} // namespace cgpui
