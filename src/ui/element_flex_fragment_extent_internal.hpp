#pragma once

#include "cgpui/core/geometry.hpp"

#include <optional>
#include <span>

namespace cgpui {
class FlexElement;

namespace flex_detail {

struct FragmentMeasure {
  float total;
  std::optional<float> first_item_end;
};

[[nodiscard]] FragmentMeasure fragment_extent(const FlexElement& root, Rect bounds, bool horizontal, bool reverse,
                                              std::span<const std::size_t> children = {},
                                              bool include_box = true);

} // namespace flex_detail
} // namespace cgpui
