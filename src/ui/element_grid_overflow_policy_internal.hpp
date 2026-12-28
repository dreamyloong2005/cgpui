#pragma once

#include "cgpui/ui/grid_overflow.hpp"
#include "cgpui/core/geometry.hpp"

#include <optional>

namespace cgpui {
class Element;
class StyledElement;
struct Style;

namespace grid_detail {
[[nodiscard]] GridOverflowAxes overflow_axes(const Element& box, const Style* style);
[[nodiscard]] bool scrollable(const Element& box, const Style* style, bool width);
[[nodiscard]] bool separates_clip(const StyledElement& box);
[[nodiscard]] std::optional<Rect> overflow_clip(const StyledElement& box);
} // namespace grid_detail
} // namespace cgpui
