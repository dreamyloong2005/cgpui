#pragma once

#include "element_flex_block_internal.hpp"

namespace cgpui::flex_detail {

[[nodiscard]] float block_line_size(const StyledElement&, Axis, const Dimension&, float available,
                                     float other, LayoutInput);
[[nodiscard]] float ratio_width_floor(const Element&, float height, LayoutInput);

} // namespace cgpui::flex_detail
