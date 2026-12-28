#pragma once

#include "element_flex_css_internal.hpp"

namespace cgpui::flex_detail {

[[nodiscard]] Distribution content_distribution(const FlexElement&, FlexAlign, float remaining,
                                                std::size_t count, Axis, bool safe);
[[nodiscard]] float cross_position(Item&, const Line&, Axis);
void place_lines(const FlexElement&, std::span<Item>, std::span<Line>, const Context&);

} // namespace cgpui::flex_detail
